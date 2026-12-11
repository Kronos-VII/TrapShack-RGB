/*---------------------------------------------------------*\
| UsbSerial.cpp                                             |
|                                                           |
|   Part of the TrapShack RGB project                       |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "UsbSerial.h"

#include <windows.h>
#include <cfgmgr32.h>

#include <algorithm>

namespace aio
{

namespace
{
    const int PARENTS = 4;

    bool StartsWith(const std::wstring& text, const wchar_t* start)
    {
        return(_wcsnicmp(text.c_str(), start, wcslen(start)) == 0);
    }
}

std::wstring UsbSerial(const std::string& hid_path)
{
    /*-----------------------------------------------------*\
    | \\?\hid#vid_...#place#{kind}  ->  hid\vid_...\place   |
    \*-----------------------------------------------------*/
    const size_t end = hid_path.rfind("#{");

    if(hid_path.compare(0, 4, "\\\\?\\") != 0 || end == std::string::npos || end <= 4)
    {
        return(std::wstring());
    }

    std::wstring id(hid_path.begin() + 4, hid_path.begin() + (std::ptrdiff_t)end);
    std::replace(id.begin(), id.end(), L'#', L'\\');

    DEVINST node;
    if(CM_Locate_DevNodeW(&node, id.data(), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS)
    {
        return(std::wstring());
    }

    /*-----------------------------------------------------*\
    | Up to the USB device itself: not its HID side (HID\)  |
    | nor one of its parts (&MI_)                           |
    \*-----------------------------------------------------*/
    for(int i = 0; i < PARENTS && CM_Get_Parent(&node, node, 0) == CR_SUCCESS; i++)
    {
        wchar_t name[MAX_DEVICE_ID_LEN];
        if(CM_Get_Device_IDW(node, name, MAX_DEVICE_ID_LEN, 0) != CR_SUCCESS)
        {
            return(std::wstring());
        }

        const std::wstring device(name);
        if(!StartsWith(device, L"USB\\VID_") || device.find(L"&MI_") != std::wstring::npos)
        {
            continue;
        }

        /* One with a & in it is Windows' own: the device has no serial number */
        const std::wstring serial = device.substr(device.rfind(L'\\') + 1);
        return(serial.find(L'&') == std::wstring::npos ? serial : std::wstring());
    }

    return(std::wstring());
}

}
