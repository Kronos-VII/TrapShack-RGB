/*---------------------------------------------------------*\
| HidapiChannel.h                                           |
|                                                           |
|   A cooler's HID interface through hidapi.                |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "aio/transport.h"

struct hid_device_;

namespace aio
{

class HidapiChannel : public HidChannel
{
public:
    explicit HidapiChannel(hid_device_* device);    /* takes ownership */
    ~HidapiChannel() override;

    HidapiChannel(const HidapiChannel&)            = delete;
    HidapiChannel& operator=(const HidapiChannel&) = delete;

    bool                                Write(const std::vector<uint8_t>& report) override;
    std::optional<std::vector<uint8_t>> Read(std::chrono::milliseconds timeout) override;
    void                                Drain() override;

private:
    hid_device_* device;
};

}
