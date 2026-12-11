/*---------------------------------------------------------*\
| HidapiChannel.cpp                                         |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "HidapiChannel.h"

#include <hidapi.h>

namespace aio
{

namespace
{
    const size_t LONGEST_REPORT = 1024;
}

HidapiChannel::HidapiChannel(hid_device_* new_device) : device(new_device)
{
}

HidapiChannel::~HidapiChannel()
{
    hid_close((hid_device*)device);
}

bool HidapiChannel::Write(const std::vector<uint8_t>& report)
{
    /* Windows pads a report to the device's own length, and counts that */
    return(!report.empty() && hid_write((hid_device*)device, report.data(), report.size()) >= (int)report.size());
}

std::optional<std::vector<uint8_t>> HidapiChannel::Read(std::chrono::milliseconds timeout)
{
    std::vector<uint8_t> report(LONGEST_REPORT);
    int                  got = hid_read_timeout((hid_device*)device, report.data(), report.size(), (int)timeout.count());

    if(got <= 0)
    {
        return(std::nullopt);
    }

    report.resize((size_t)got);
    return(report);
}

void HidapiChannel::Drain()
{
    unsigned char report[LONGEST_REPORT];

    for(int i = 0; i < 64 && hid_read_timeout((hid_device*)device, report, sizeof(report), 0) > 0; i++)
    {
    }
}

}
