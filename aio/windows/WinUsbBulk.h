/*---------------------------------------------------------*\
| WinUsbBulk.h                                              |
|                                                           |
|   A screen's bulk pipes through WinUSB, for devices whose |
|   bulk function has no device interface GUID (the Ryujin  |
|   III): it is opened by its physical device name.         |
|                                                           |
|   Adapted from killryujin's winusb_bulk.py                |
|   (MIT, copyright 2026 killryujin contributors,           |
|   https://github.com/kuroame-dev/killryujin, licence in   |
|   LICENSE-killryujin.txt next to this file).              |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "aio/transport.h"

namespace aio
{

class WinUsbBulk : public BulkChannel
{
public:
    /*-----------------------------------------------------*\
    | Windows' names (USB\VID_1CBE&PID_0088\serial) of what |
    | is plugged in and starts like this                    |
    \*-----------------------------------------------------*/
    static std::vector<std::wstring>   Find(const std::wstring& start);

    /*-----------------------------------------------------*\
    | The one device whose name starts like this. Nothing   |
    | when it is missing, or when there is more than one    |
    | (they cannot be told apart yet); why goes in reason.  |
    \*-----------------------------------------------------*/
    static std::unique_ptr<WinUsbBulk> Open(const std::wstring& start, std::string& reason);

    ~WinUsbBulk() override;

    WinUsbBulk(const WinUsbBulk&)            = delete;
    WinUsbBulk& operator=(const WinUsbBulk&) = delete;

    bool                                Write(const std::vector<uint8_t>& data, std::chrono::milliseconds timeout) override;
    std::optional<std::vector<uint8_t>> Read(std::chrono::milliseconds timeout) override;
    std::string                         Product() override;

private:
    struct Handles;

    explicit WinUsbBulk(std::unique_ptr<Handles> handles);

    bool                  Ready();

    /* To or from the buffer: how many bytes, or nothing when it failed */
    std::optional<size_t> Transfer(uint8_t pipe, size_t size, std::chrono::milliseconds timeout);

    std::unique_ptr<Handles> handles;
};

}
