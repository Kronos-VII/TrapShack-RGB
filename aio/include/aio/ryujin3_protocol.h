// Wire format of the ASUS ROG Ryujin III family, as one set of pure functions.
//
// Reports are 65 bytes and start with 0xEC. Sources: killryujin (MIT) for the
// screen, and the status and duty layout documented by liquidctl, both from
// captures of the White Edition and Extreme.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "aio/registry.h"

namespace aio::ryujin3
{

constexpr uint16_t kVendorId     = 0x0B05;
constexpr size_t   kReportLength = 65;
constexpr uint16_t kLcdWidth     = 320;
constexpr uint16_t kLcdHeight    = 240;
constexpr size_t   kFrameBytes   = static_cast<size_t>(kLcdWidth) * kLcdHeight * 3;

// Requests and the header their reply carries
constexpr uint8_t kRequestFirmware = 0x82;
constexpr uint8_t kReplyFirmware   = 0x02;
constexpr uint8_t kRequestStatus   = 0x99;
constexpr uint8_t kReplyStatus     = 0x19;
constexpr uint8_t kRequestDuty     = 0x9A;
constexpr uint8_t kReplyDuty       = 0x1A;

constexpr uint8_t kModeBuiltIn     = 0x04;  // the cooler's own liquid animation
constexpr uint8_t kModeFramebuffer = 0x20;  // frames pushed over USB bulk

std::vector<uint8_t> Request(uint8_t request);
std::vector<uint8_t> SetDuties(uint8_t pump_percent, uint8_t fan_percent);
std::vector<uint8_t> SwitchMode(uint8_t mode);
std::vector<uint8_t> Wake();
std::vector<uint8_t> FlushFramebuffer();

struct Sensors
{
    float liquid_celsius = 0.0f;
    int   pump_rpm       = 0;
    int   fan_rpm        = 0;
};

struct Duties
{
    uint8_t pump_percent = 0;
    uint8_t fan_percent  = 0;
};

// Each returns nothing if the report is too short or is not the expected reply
std::optional<Sensors>     DecodeStatus(const std::vector<uint8_t>& report);
std::optional<Duties>      DecodeDuties(const std::vector<uint8_t>& report);
std::optional<std::string> DecodeFirmware(const std::vector<uint8_t>& report);

void RegisterModels(Registry& registry);

} // namespace aio::ryujin3
