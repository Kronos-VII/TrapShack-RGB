// Shared vocabulary for every device driver.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace aio
{

using Clock = std::chrono::steady_clock;

struct UsbId
{
    uint16_t vid = 0;
    uint16_t pid = 0;
};

constexpr bool operator==(UsbId a, UsbId b)
{
    return a.vid == b.vid && a.pid == b.pid;
}

// Verified: someone ran it on real hardware. Experimental: written from
// published protocol notes only, so writes stay off until the user opts in.
enum class Support
{
    Verified,
    Experimental
};

enum class ScreenShape
{
    Rectangle,
    Circle
};

struct ScreenSpec
{
    uint16_t                  width              = 0;
    uint16_t                  height             = 0;
    ScreenShape               shape              = ScreenShape::Rectangle;
    std::chrono::milliseconds min_frame_interval{0};    // frames sent sooner than this are dropped
};

struct CoolingSpec
{
    uint8_t pump_channels      = 0;
    uint8_t fan_channels       = 0;
    uint8_t pump_floor_percent = 0; // a pump is never commanded below this
    uint8_t fan_floor_percent  = 0; // nor a fan below the speed it reliably spins at
};

enum class DriverKind
{
    Ryujin3,
    Turzx
};

struct DeviceModel
{
    std::string                name;
    UsbId                      id;
    Support                    support = Support::Experimental;
    std::optional<ScreenSpec>  screen;
    std::optional<CoolingSpec> cooling;
    std::string                firmware_prefix;   // nothing is written until the device reports a firmware starting with this
    int                        hid_interface = -1;  // the USB interface that carries its HID reports; -1 when it has only one
    DriverKind                 driver = DriverKind::Ryujin3;
    unsigned                   turn   = 0;          // how its screen usually sits, in degrees clockwise
};

enum class Status
{
    Ok,
    Refused, // blocked by policy, nothing was sent to the device
    Failed   // sent, but the device did not accept it
};

} // namespace aio
