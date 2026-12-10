/*---------------------------------------------------------*\
| WinUsbBulk.h                                              |
|                                                           |
|   A screen's bulk OUT pipe through WinUSB, for coolers    |
|   whose bulk function has no device interface GUID (the  |
|   Ryujin III): it is opened by its physical device name.  |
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

#include "aio/transport.h"

namespace aio
{

class WinUsbBulk : public BulkChannel
{
public:
    /*-----------------------------------------------------*\
    | Interface 0 of the USB device vid:pid. Nothing when   |
    | it is missing, or when more than one such device is   |
    | plugged in (they cannot be told apart yet); why goes  |
    | in reason.                                            |
    \*-----------------------------------------------------*/
    static std::unique_ptr<WinUsbBulk> Open(uint16_t vid, uint16_t pid, std::string& reason);

    ~WinUsbBulk() override;

    WinUsbBulk(const WinUsbBulk&)            = delete;
    WinUsbBulk& operator=(const WinUsbBulk&) = delete;

    bool Write(const std::vector<uint8_t>& data, std::chrono::milliseconds timeout) override;

private:
    struct Handles;

    explicit WinUsbBulk(std::unique_ptr<Handles> handles);
    bool     WriteChunk(const uint8_t* data, size_t size, std::chrono::milliseconds timeout);

    std::unique_ptr<Handles> handles;
};

}
