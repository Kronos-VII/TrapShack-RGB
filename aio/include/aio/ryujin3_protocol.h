// Wire format of the ASUS ROG Ryujin III family, as one set of pure functions.
//
// Reports are 65 bytes and start with 0xEC; every command is answered, and
// what the cooler reports unasked starts with 0xEE. Sources: the status and
// duty layout documented by liquidctl; for the screen, killryujin, cleancode
// and ryujin-iii-lcd-linux (all MIT), the last from a capture of Armoury
// Crate. Checked on a Ryujin III 360 (AURJ2-S750-0108) in December 2026.
//
// Live frames, as that cooler takes them:
//   51 20                    live mode                   -> EC 51
//   a first frame            it only starts the transfer
//   7F 03 <frame size>       announces the next frame    -> EC 7F 00, or 02: refused
//   a frame                                              -> EE 20 once it is on the glass
//   7F 03 <frame size>       and so on
// It then shows the last frame for as long as nothing else is asked of it.
// The "wake" command (5C 10) killryujin sends first ends live mode within a
// second, so it is not used.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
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

constexpr uint8_t kRequestItem     = 0xD0;
constexpr uint8_t kReplyItem       = 0x50;
constexpr uint8_t kReplyShowItem   = 0x51;
constexpr uint8_t kReplyAnnounce   = 0x7F;

// What the cooler reports unasked
constexpr uint8_t kFrameShown      = 0x20;

// What the screen shows: kind, type, slot
using ScreenItem = std::array<uint8_t, 3>;

constexpr ScreenItem kLive{0x20, 0, 0};     // frames pushed over USB bulk
constexpr ScreenItem kOff{0, 0, 0};         // dark (MODE_OFF in killryujin)
constexpr ScreenItem kRogClip{0x14, 0, 0};  // the cooler's own animation

std::vector<uint8_t> Request(uint8_t request);
std::vector<uint8_t> SetDuties(uint8_t pump_percent, uint8_t fan_percent);
std::vector<uint8_t> ShowItem(const ScreenItem& item);
std::vector<uint8_t> AnnounceFrame();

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
std::optional<ScreenItem>  DecodeItem(const std::vector<uint8_t>& report);
std::optional<bool>        DecodeShowItem(const std::vector<uint8_t>& report);   // always true
std::optional<bool>        DecodeAnnounce(const std::vector<uint8_t>& report);   // was it accepted?
std::optional<bool>        DecodeFrameShown(const std::vector<uint8_t>& report); // always true

void RegisterModels(Registry& registry);

} // namespace aio::ryujin3
