// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/ryujin3_protocol.h"

#include <initializer_list>
#include <utility>

namespace aio::ryujin3
{
namespace
{

constexpr uint8_t kPrefix = 0xEC;

constexpr uint8_t kCommandSetDuties = 0x1A;
constexpr uint8_t kCommandSwitch    = 0x51;
constexpr uint8_t kCommandDisplay   = 0x5C;
constexpr uint8_t kCommandFlush     = 0x7F;

constexpr uint8_t kDutyChannel = 1;
constexpr uint8_t kDisplayWake = 0x10;

constexpr size_t kFirmwareStart  = 3;
constexpr size_t kFirmwareLength = 15;
constexpr size_t kTemperature    = 5;   // whole degrees, then tenths
constexpr size_t kPumpSpeed      = 7;
constexpr size_t kFanSpeed       = 10;
constexpr size_t kPumpDuty       = 4;
constexpr size_t kFanDuty        = 5;

// Quiet at idle, and well above the 800 rpm a pump spins at 0 % (documented
// by liquidctl), so a bad curve cannot starve the loop.
constexpr uint8_t kPumpFloorPercent = 20;

// The fan in the pump block does not spin below 30 % (documented by liquidctl)
constexpr uint8_t kFanFloorPercent = 30;

// Firmware strings seen on these coolers: "AURJ2-S750-0108", "AURJ3-S5F9-0104"
constexpr const char* kFirmwarePrefix = "AURJ";

// Interface 0 is the screen's bulk pipe, interface 1 the HID reports
constexpr int kHidInterface = 1;

std::vector<uint8_t> Command(uint8_t command, std::initializer_list<uint8_t> payload)
{
    std::vector<uint8_t> report(kReportLength, 0);
    report[0] = kPrefix;
    report[1] = command;

    size_t at = 2;
    for(uint8_t byte : payload)
    {
        report[at++] = byte;
    }

    return report;
}

bool IsReply(const std::vector<uint8_t>& report, uint8_t header, size_t needed)
{
    return report.size() >= needed && report[0] == kPrefix && report[1] == header;
}

uint16_t LittleEndian(const std::vector<uint8_t>& report, size_t at)
{
    return static_cast<uint16_t>(report[at] | (report[at + 1] << 8));
}

DeviceModel Model(const char* name, uint16_t pid)
{
    ScreenSpec screen;
    screen.width              = kLcdWidth;
    screen.height             = kLcdHeight;
    screen.shape              = ScreenShape::Rectangle;
    screen.min_frame_interval = std::chrono::milliseconds(40);     // faster frames make the firmware fall back to its own clip

    return {name, {kVendorId, pid}, Support::Experimental, screen, CoolingSpec{1, 1, kPumpFloorPercent, kFanFloorPercent}, kFirmwarePrefix, kHidInterface};
}

} // namespace

std::vector<uint8_t> Request(uint8_t request)
{
    return Command(request, {});
}

std::vector<uint8_t> SetDuties(uint8_t pump_percent, uint8_t fan_percent)
{
    return Command(kCommandSetDuties, {kDutyChannel, pump_percent, fan_percent});
}

std::vector<uint8_t> SwitchMode(uint8_t mode)
{
    return Command(kCommandSwitch, {mode});
}

std::vector<uint8_t> Wake()
{
    return Command(kCommandDisplay, {kDisplayWake});
}

std::vector<uint8_t> FlushFramebuffer()
{
    return Command(kCommandFlush, {0x03, 0x00, 0x84, 0x03});
}

std::optional<Sensors> DecodeStatus(const std::vector<uint8_t>& report)
{
    if(!IsReply(report, kReplyStatus, kFanSpeed + 2))
    {
        return std::nullopt;
    }

    Sensors sensors;
    sensors.liquid_celsius = report[kTemperature] + report[kTemperature + 1] / 10.0f;
    sensors.pump_rpm       = LittleEndian(report, kPumpSpeed);
    sensors.fan_rpm        = LittleEndian(report, kFanSpeed);
    return sensors;
}

std::optional<Duties> DecodeDuties(const std::vector<uint8_t>& report)
{
    if(!IsReply(report, kReplyDuty, kFanDuty + 1))
    {
        return std::nullopt;
    }

    return Duties{report[kPumpDuty], report[kFanDuty]};
}

std::optional<std::string> DecodeFirmware(const std::vector<uint8_t>& report)
{
    if(!IsReply(report, kReplyFirmware, kFirmwareStart + kFirmwareLength))
    {
        return std::nullopt;
    }

    std::string firmware;
    for(size_t i = kFirmwareStart; i < kFirmwareStart + kFirmwareLength && report[i] != 0; i++)
    {
        firmware.push_back(static_cast<char>(report[i]));
    }

    return firmware;
}

void RegisterModels(Registry& registry)
{
    registry.Add(Model("ASUS ROG Ryujin III White Edition", 0x1ADA));
    registry.Add(Model("ASUS ROG Ryujin III Extreme", 0x1BCB));
    registry.Add(Model("ASUS ROG Ryujin III 360", 0x1AA2));
    registry.Add(Model("ASUS ROG Ryujin III EVA", 0x1ADE));
}

} // namespace aio::ryujin3
