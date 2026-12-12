// How a driver reaches the hardware. Real implementations wrap hidapi and
// WinUSB; tests use scripted fakes, so protocol code never needs a device.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aio
{

class HidChannel
{
public:
    virtual ~HidChannel() = default;

    virtual bool                                 Write(const std::vector<uint8_t>& report) = 0;
    virtual std::optional<std::vector<uint8_t>>  Read(std::chrono::milliseconds timeout) = 0;
    virtual void                                 Drain() = 0;   // drop reports the device sent unasked
};

class BulkChannel
{
public:
    virtual ~BulkChannel() = default;

    virtual bool                                 Write(const std::vector<uint8_t>& data, std::chrono::milliseconds timeout) = 0;
    virtual std::optional<std::vector<uint8_t>>  Read(std::chrono::milliseconds timeout) = 0;   // one packet
    virtual std::string                          Product() = 0;     // the name the device gives itself over USB
};

} // namespace aio
