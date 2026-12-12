/*---------------------------------------------------------*\
| WinUsbBulk.cpp                                            |
|                                                           |
|   Adapted from killryujin's winusb_bulk.py                |
|   (MIT, copyright 2026 killryujin contributors).          |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "WinUsbBulk.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <devpropdef.h>
#include <setupapi.h>
#include <winusb.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <vector>

namespace aio
{

namespace
{
    const UCHAR     USUAL_OUT       = 0x01;
    const UCHAR     USUAL_IN        = 0x81;
    const USHORT    ENGLISH         = 0x0409;
    const size_t    CHUNK           = 4096;     /* one large write fails on this stack (error 433); 4 KiB pieces work */
    const size_t    PACKET          = 512;
    const DWORD     CANCEL_WAIT_MS  = 2000;

    /* DEVPKEY_Device_PDOName, spelled out so no INITGUID is needed */
    const DEVPROPKEY PDO_NAME =
    {
        { 0xA45C254E, 0xDF1C, 0x4EFD, { 0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0 } }, 16
    };

    struct Found
    {
        std::wstring    name;       /* USB\VID_x&PID_y...\place */
        std::wstring    physical;
    };

    std::vector<Found> FindAll(const std::wstring& start)
    {
        std::vector<Found> found;

        HDEVINFO list = SetupDiGetClassDevsW(NULL, L"USB", NULL, DIGCF_PRESENT | DIGCF_ALLCLASSES);
        if(list == INVALID_HANDLE_VALUE)
        {
            return(found);
        }

        SP_DEVINFO_DATA info;
        info.cbSize = sizeof(info);

        for(DWORD index = 0; SetupDiEnumDeviceInfo(list, index, &info); index++)
        {
            wchar_t instance[512];

            if(!SetupDiGetDeviceInstanceIdW(list, &info, instance, 512, NULL) || _wcsnicmp(instance, start.c_str(), start.size()) != 0)
            {
                continue;
            }

            DEVPROPTYPE type   = 0;
            DWORD       needed = 0;
            SetupDiGetDevicePropertyW(list, &info, &PDO_NAME, &type, NULL, 0, &needed, 0);

            if(needed < sizeof(wchar_t))
            {
                continue;
            }

            std::vector<wchar_t> name(needed / sizeof(wchar_t) + 1, L'\0');
            if(SetupDiGetDevicePropertyW(list, &info, &PDO_NAME, &type, (PBYTE)name.data(), needed, NULL, 0))
            {
                found.push_back({ instance, name.data() });
            }
        }

        SetupDiDestroyDeviceInfoList(list);
        return(found);
    }

    /* The first bulk pipe in one direction, or the usual one when the device won't say */
    UCHAR FindPipe(WINUSB_INTERFACE_HANDLE usb, bool in)
    {
        WINUSB_PIPE_INFORMATION pipe;

        for(UCHAR index = 0; WinUsb_QueryPipe(usb, 0, index, &pipe); index++)
        {
            if(pipe.PipeType == UsbdPipeTypeBulk && (USB_ENDPOINT_DIRECTION_IN(pipe.PipeId) != 0) == in)
            {
                return(pipe.PipeId);
            }
        }
        return(in ? USUAL_IN : USUAL_OUT);
    }
}

struct WinUsbBulk::Handles
{
    HANDLE                      file      = INVALID_HANDLE_VALUE;
    WINUSB_INTERFACE_HANDLE     usb       = NULL;
    HANDLE                      event     = NULL;
    UCHAR                       out       = USUAL_OUT;
    UCHAR                       in        = USUAL_IN;

    /* Kept here, not on the stack: a transfer the driver is slow to cancel still has them */
    bool                        in_flight = false;
    OVERLAPPED                  overlapped;
    std::vector<UCHAR>          buffer    = std::vector<UCHAR>(CHUNK);

    ~Handles()
    {
        if(usb != NULL)
        {
            WinUsb_Free(usb);
        }
        if(event != NULL)
        {
            CloseHandle(event);
        }
        if(file != INVALID_HANDLE_VALUE)
        {
            CloseHandle(file);
        }
    }
};

std::vector<std::wstring> WinUsbBulk::Find(const std::wstring& start)
{
    std::vector<std::wstring> names;
    for(const Found& device : FindAll(start))
    {
        names.push_back(device.name);
    }
    return(names);
}

std::unique_ptr<WinUsbBulk> WinUsbBulk::Open(const std::wstring& start, std::string& reason)
{
    const std::vector<Found> found = FindAll(start);

    if(found.size() != 1)
    {
        reason = found.empty() ? "its screen interface (WinUSB) was not found"
                               : "more than one of this model is plugged in, and their screens cannot be told apart yet";
        return(nullptr);
    }

    std::unique_ptr<Handles> handles = std::make_unique<Handles>();
    std::wstring             path    = L"\\\\?\\GLOBALROOT" + found[0].physical;

    handles->file = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    if(handles->file == INVALID_HANDLE_VALUE)
    {
        reason = "its screen interface would not open (error " + std::to_string(GetLastError()) + ")";
        return(nullptr);
    }

    if(!WinUsb_Initialize(handles->file, &handles->usb))
    {
        handles->usb = NULL;
        reason = "WinUSB would not take its screen interface (error " + std::to_string(GetLastError()) + ")";
        return(nullptr);
    }

    handles->event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if(handles->event == NULL)
    {
        reason = "out of system resources";
        return(nullptr);
    }

    handles->out = FindPipe(handles->usb, false);
    handles->in  = FindPipe(handles->usb, true);

    UCHAR no_zero_length_packets = 0;
    WinUsb_SetPipePolicy(handles->usb, handles->out, SHORT_PACKET_TERMINATE, sizeof(no_zero_length_packets), &no_zero_length_packets);

    return(std::unique_ptr<WinUsbBulk>(new WinUsbBulk(std::move(handles))));
}

WinUsbBulk::WinUsbBulk(std::unique_ptr<Handles> new_handles) : handles(std::move(new_handles))
{
}

WinUsbBulk::~WinUsbBulk()
{
    if(handles->in_flight)
    {
        /* One more try at cancelling it. If it still will not end, its
           memory is left behind: the driver would write into freed memory */
        WinUsb_AbortPipe(handles->usb, handles->out);
        WinUsb_AbortPipe(handles->usb, handles->in);
        if(WaitForSingleObject(handles->event, CANCEL_WAIT_MS) != WAIT_OBJECT_0)
        {
            handles.release();
        }
    }
}

bool WinUsbBulk::Write(const std::vector<uint8_t>& data, std::chrono::milliseconds timeout)
{
    ULONG timeout_ms = (ULONG)std::max<long long>(100, timeout.count());
    WinUsb_SetPipePolicy(handles->usb, handles->out, PIPE_TRANSFER_TIMEOUT, sizeof(timeout_ms), &timeout_ms);

    for(size_t offset = 0; offset < data.size(); offset += CHUNK)
    {
        const size_t size = std::min(CHUNK, data.size() - offset);

        if(Ready())
        {
            std::copy_n(data.begin() + (std::ptrdiff_t)offset, size, handles->buffer.begin());
        }
        if(!Transfer(handles->out, size, std::chrono::milliseconds(timeout_ms)))
        {
            /* Clear the pipe so the next frame starts clean */
            WinUsb_AbortPipe(handles->usb, handles->out);
            WinUsb_ResetPipe(handles->usb, handles->out);
            return(false);
        }
    }

    return(true);
}

std::optional<std::vector<uint8_t>> WinUsbBulk::Read(std::chrono::milliseconds timeout)
{
    const std::optional<size_t> size = Transfer(handles->in, PACKET, timeout);

    if(!size)
    {
        return(std::nullopt);
    }
    return(std::vector<uint8_t>(handles->buffer.begin(), handles->buffer.begin() + (std::ptrdiff_t)*size));
}

std::string WinUsbBulk::Product()
{
    USB_DEVICE_DESCRIPTOR device = {};
    wchar_t               text[128] = {};       /* length and type first, then the name */
    ULONG                 got = 0;
    std::string           name;

    if(WinUsb_GetDescriptor(handles->usb, USB_DEVICE_DESCRIPTOR_TYPE, 0, 0, (PUCHAR)&device, sizeof(device), &got) && device.iProduct != 0
    && WinUsb_GetDescriptor(handles->usb, USB_STRING_DESCRIPTOR_TYPE, device.iProduct, ENGLISH, (PUCHAR)text, sizeof(text) - sizeof(wchar_t), &got))
    {
        for(const wchar_t* c = text + 1; *c != L'\0'; c++)
        {
            name.push_back(*c < 128 ? (char)*c : '?');
        }
    }
    return(name);
}

/*---------------------------------------------------------*\
| A transfer that was cancelled but has not ended still     |
| owns the buffer                                           |
\*---------------------------------------------------------*/
bool WinUsbBulk::Ready()
{
    handles->in_flight = handles->in_flight && WaitForSingleObject(handles->event, 0) != WAIT_OBJECT_0;
    return(!handles->in_flight);
}

std::optional<size_t> WinUsbBulk::Transfer(uint8_t pipe, size_t size, std::chrono::milliseconds timeout)
{
    if(!Ready())
    {
        return(std::nullopt);
    }

    ZeroMemory(&handles->overlapped, sizeof(handles->overlapped));
    handles->overlapped.hEvent = handles->event;
    ResetEvent(handles->event);

    const BOOL done = USB_ENDPOINT_DIRECTION_IN(pipe) ? WinUsb_ReadPipe(handles->usb, pipe, handles->buffer.data(), (ULONG)size, NULL, &handles->overlapped)
                                                      : WinUsb_WritePipe(handles->usb, pipe, handles->buffer.data(), (ULONG)size, NULL, &handles->overlapped);

    if(!done && GetLastError() != ERROR_IO_PENDING)
    {
        return(std::nullopt);
    }

    if(WaitForSingleObject(handles->event, (DWORD)timeout.count()) != WAIT_OBJECT_0)
    {
        CancelIoEx(handles->file, &handles->overlapped);
        handles->in_flight = (WaitForSingleObject(handles->event, CANCEL_WAIT_MS) != WAIT_OBJECT_0);
        return(std::nullopt);
    }

    /*-----------------------------------------------------*\
    | On a GLOBALROOT handle GetOverlappedResult reports    |
    | error 433 even for a write that completed; the        |
    | NTSTATUS the driver left in the OVERLAPPED is the     |
    | real answer (negative = failed)                       |
    \*-----------------------------------------------------*/
    if((((DWORD)handles->overlapped.Internal) & 0x80000000u) != 0)
    {
        return(std::nullopt);
    }
    return((size_t)handles->overlapped.InternalHigh);
}

}
