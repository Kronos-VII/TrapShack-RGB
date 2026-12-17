// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/ryujin3_protocol.h"

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace aio::ryujin3
{
namespace
{

constexpr uint8_t kPrefix      = 0xEC;
constexpr uint8_t kEventPrefix = 0xEE;

constexpr uint8_t kCommandSetDuties = 0x1A;
constexpr uint8_t kCommandShowItem  = 0x51;
constexpr uint8_t kCommandAnnounce  = 0x7F;
constexpr uint8_t kCommandDisplay   = 0x5C;

constexpr uint8_t kDutyChannel = 1;
constexpr uint8_t kToScreen    = 0x03;  // announced bytes go to the glass, not to storage
constexpr uint8_t kAccepted    = 0x00;

constexpr size_t kFirmwareStart  = 3;
constexpr size_t kFirmwareLength = 15;
constexpr size_t kTemperature    = 5;   // whole degrees, then tenths
constexpr size_t kPumpSpeed      = 7;
constexpr size_t kFanSpeed       = 10;
constexpr size_t kPumpDuty       = 4;
constexpr size_t kFanDuty        = 5;
constexpr size_t kDutyChannelAt  = 3;
constexpr size_t kAnnounceResult = 2;
constexpr size_t kItem           = 5;
constexpr size_t kDisplayStart   = 2;
constexpr size_t kDisplayEnd     = 21;

constexpr uint8_t kSetDisplay     = 0x01;
constexpr uint8_t kFullBrightness = 0x64;

// Where the standby brightness is, with what it shows right after it
size_t StandbyAt(DisplayLayout layout)
{
    return layout == DisplayLayout::S750 ? 12 : 15;
}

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
    screen.min_frame_interval = std::chrono::milliseconds(20);     // only a limit: it reports each frame, about 28 ms after it was sent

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

std::vector<uint8_t> ShowItem(const ScreenItem& item)
{
    return Command(kCommandShowItem, {item[0], item[1], item[2]});
}

std::vector<uint8_t> AnnounceFrame()
{
    return Command(kCommandAnnounce, {kToScreen, kFrameBytes & 0xFF, (kFrameBytes >> 8) & 0xFF, (kFrameBytes >> 16) & 0xFF});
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
    // The receipt for setting the speeds has the same header, without a channel
    if(!IsReply(report, kReplyDuty, kFanDuty + 1) || report[kDutyChannelAt] != kDutyChannel)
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

std::optional<ScreenItem> DecodeItem(const std::vector<uint8_t>& report)
{
    if(!IsReply(report, kReplyItem, kItem + 3))
    {
        return std::nullopt;
    }

    return ScreenItem{report[kItem], report[kItem + 1], report[kItem + 2]};
}

std::optional<bool> DecodeShowItem(const std::vector<uint8_t>& report)
{
    return IsReply(report, kReplyShowItem, 2) ? std::optional<bool>(true) : std::nullopt;
}

std::optional<bool> DecodeAnnounce(const std::vector<uint8_t>& report)
{
    if(!IsReply(report, kReplyAnnounce, kAnnounceResult + 1))
    {
        return std::nullopt;
    }

    return report[kAnnounceResult] == kAccepted;
}

std::optional<bool> DecodeFrameShown(const std::vector<uint8_t>& report)
{
    const bool shown = report.size() >= 2 && report[0] == kEventPrefix && report[1] == kFrameShown;
    return shown ? std::optional<bool>(true) : std::nullopt;
}

std::optional<std::vector<uint8_t>> DecodeDisplay(const std::vector<uint8_t>& report)
{
    const bool settings = IsReply(report, kReplyDisplay, kDisplayEnd)
                       && std::any_of(report.begin() + kDisplayStart, report.begin() + kDisplayEnd, [](uint8_t byte) { return byte != 0; });
    return settings ? std::optional<std::vector<uint8_t>>(report) : std::nullopt;
}

std::optional<bool> DecodeDisplaySet(const std::vector<uint8_t>& report)
{
    return IsReply(report, kReplyDisplay, 2) ? std::optional<bool>(true) : std::nullopt;
}

std::optional<DisplayLayout> LayoutOf(const std::string& firmware)
{
    if(firmware.find("-S750-") != std::string::npos)
    {
        return DisplayLayout::S750;
    }
    if(firmware.find("-S5F9-") != std::string::npos)
    {
        return DisplayLayout::S5F9;
    }
    return std::nullopt;
}

Standby DecodeStandby(const std::vector<uint8_t>& display, DisplayLayout layout)
{
    return {display[StandbyAt(layout)], display[StandbyAt(layout) + 1]};
}

std::optional<std::vector<uint8_t>> SetStandby(const std::vector<uint8_t>& display, DisplayLayout layout, const Standby& standby)
{
    std::vector<uint8_t> report = Command(kCommandDisplay, {kSetDisplay});
    std::copy(display.begin() + kDisplayStart + 1, display.begin() + kDisplayEnd, report.begin() + kDisplayStart + 1);

    if(layout == DisplayLayout::S750)
    {
        if(display[7] != kFullBrightness)
        {
            return std::nullopt;
        }
        report[3] = 0;
        report[4] = kFullBrightness;
        report[6] = display[8] == 0 ? 1 : 0;    // nothing up with the PC on
    }
    else
    {
        if(display[9] == 0)
        {
            return std::nullopt;
        }
        report[5] = display[9];
        report[6] = report[7] = report[8] = 0;
    }

    report[StandbyAt(layout)]     = standby.brightness;
    report[StandbyAt(layout) + 1] = standby.kind;
    return report;
}

void RegisterModels(Registry& registry)
{
    registry.Add(Model("ASUS ROG Ryujin III White Edition", 0x1ADA));
    registry.Add(Model("ASUS ROG Ryujin III Extreme", 0x1BCB));
    registry.Add(Model("ASUS ROG Ryujin III 360", 0x1AA2));
    registry.Add(Model("ASUS ROG Ryujin III EVA", 0x1ADE));
}

} // namespace aio::ryujin3
