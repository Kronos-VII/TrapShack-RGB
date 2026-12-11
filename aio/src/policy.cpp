// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/policy.h"

#include <algorithm>
#include <utility>

namespace aio
{
namespace
{

constexpr float    kCoolCelsius      = 30.0f;  // at or below: the quiet levels
constexpr float    kHotCelsius       = 40.0f;  // at or above: full speed
constexpr float    kColdestCelsius   = 1.0f;   // readings outside these are a broken sensor
constexpr float    kHottestCelsius   = 99.0f;
constexpr unsigned kQuietPumpPercent = 60;
constexpr unsigned kQuietFanPercent  = 40;
constexpr unsigned kBlindPumpPercent = 100;    // no coolant reading
constexpr unsigned kBlindFanPercent  = 60;

unsigned Between(unsigned quiet, float coolant)
{
    const float share = std::clamp((coolant - kCoolCelsius) / (kHotCelsius - kCoolCelsius), 0.0f, 1.0f);
    return quiet + static_cast<unsigned>(share * static_cast<float>(100 - quiet) + 0.5f);
}

} // namespace

WritePolicy::WritePolicy(Support tier, std::string firmware_prefix)
    : tier_(tier), firmware_prefix_(std::move(firmware_prefix))
{
}

void WritePolicy::SetFirmware(const std::optional<std::string>& firmware)
{
    firmware_trusted_ = firmware && !firmware_prefix_.empty() && firmware->rfind(firmware_prefix_, 0) == 0;
}

bool PlausibleCoolant(float celsius)
{
    return celsius >= kColdestCelsius && celsius <= kHottestCelsius;
}

CoolingLevels HandBackLevels(std::optional<float> coolant_celsius, const CoolingSpec& spec)
{
    CoolingLevels levels;
    if(coolant_celsius)
    {
        levels.pump_percent = Between(kQuietPumpPercent, *coolant_celsius);
        levels.fan_percent  = Between(kQuietFanPercent, *coolant_celsius);
    }
    else
    {
        levels.pump_percent = kBlindPumpPercent;
        levels.fan_percent  = kBlindFanPercent;
    }

    levels.pump_percent = std::max<unsigned>(levels.pump_percent, spec.pump_floor_percent);
    levels.fan_percent  = std::max<unsigned>(levels.fan_percent, spec.fan_floor_percent);
    return levels;
}

void FlashGate::Confirm(Clock::time_point now)
{
    if(!locked_)
    {
        confirmed_at_ = now;
    }
}

bool FlashGate::TryBegin(Clock::time_point now)
{
    if(locked_ || !confirmed_at_)
    {
        return false;
    }

    const bool fresh = now - *confirmed_at_ <= kConfirmationWindow;
    confirmed_at_.reset();
    return fresh;
}

void FlashGate::RecordFailure()
{
    locked_ = true;
    confirmed_at_.reset();
}

void FlashGate::Unlock()
{
    locked_ = false;
}

void CoolingWatch::Feed(const CoolingReading& reading, Clock::time_point now)
{
    const bool stopped = reading.pump_rpm && *reading.pump_rpm == 0;
    const bool hot     = reading.coolant_celsius && PlausibleCoolant(*reading.coolant_celsius)
                      && *reading.coolant_celsius >= kHotLiquidCelsius;

    if(!stopped) stopped_since_.reset();
    else if(!stopped_since_) stopped_since_ = now;

    if(!hot) hot_since_.reset();
    else if(!hot_since_) hot_since_ = now;

    if(stopped_since_ && now - *stopped_since_ >= kPumpStoppedFor)  alert_ = CoolingAlert::PumpStopped;
    else if(hot_since_ && now - *hot_since_ >= kLiquidHotFor)       alert_ = CoolingAlert::LiquidHot;
    else                                                            alert_ = CoolingAlert::None;
}

void CoolingWatch::Clear()
{
    stopped_since_.reset();
    hot_since_.reset();
    alert_ = CoolingAlert::None;
}

} // namespace aio
