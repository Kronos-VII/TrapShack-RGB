// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/guarded.h"

#include <algorithm>
#include <utility>

namespace aio
{

GuardedScreen::GuardedScreen(const DeviceModel& model, ScreenDriver& driver, const WritePolicy& policy, FlashWriter* flash)
    : spec_(model.screen), driver_(driver), flash_(flash), policy_(policy)
{
}

bool GuardedScreen::MayShow(Clock::time_point now) const
{
    if(!spec_ || !policy_.MayControl())
    {
        return false;
    }

    return !last_pushed_ || now - *last_pushed_ >= spec_->min_frame_interval;
}

Status GuardedScreen::Push(Clock::time_point now)
{
    last_pushed_ = now;
    return driver_.PushFrame(*current_);
}

Status GuardedScreen::Show(const Frame& image, Fit fit, Clock::time_point now)
{
    if(!MayShow(now))
    {
        return Status::Refused;
    }

    std::optional<Frame> fitted = FitToScreen(image, *spec_, fit);
    if(!fitted)
    {
        return Status::Refused;
    }

    current_ = std::move(fitted);
    return Push(now);
}

Status GuardedScreen::Repeat(Clock::time_point now)
{
    if(!current_ || !MayShow(now))
    {
        return Status::Refused;
    }

    return Push(now);
}

Status GuardedScreen::Store(const std::vector<Frame>& images, Fit fit, std::chrono::milliseconds frame_time, Clock::time_point now)
{
    if(!spec_ || flash_ == nullptr || images.empty() || !policy_.MayControl())
    {
        return Status::Refused;
    }

    // Every image is checked before the confirmation is used up
    std::vector<Frame> fitted;
    fitted.reserve(images.size());
    for(const Frame& image : images)
    {
        std::optional<Frame> one = FitToScreen(image, *spec_, fit);
        if(!one)
        {
            return Status::Refused;
        }
        fitted.push_back(std::move(*one));
    }

    if(!gate_.TryBegin(now))
    {
        return Status::Refused;
    }

    const Status status = flash_->StoreToFlash(fitted, frame_time);
    if(status != Status::Ok)
    {
        gate_.RecordFailure();
    }
    return status;
}

Status GuardedScreen::ShowBuiltIn()
{
    if(!spec_ || !policy_.MayControl())
    {
        return Status::Refused;
    }

    current_.reset();
    return driver_.ShowBuiltIn();
}

Status GuardedScreen::SwitchOff()
{
    if(!spec_ || !policy_.MayControl())
    {
        return Status::Refused;
    }

    current_.reset();
    return driver_.SwitchOff();
}

Status GuardedScreen::RestoreStandby()
{
    return spec_ && policy_.MayControl() ? driver_.RestoreStandby() : Status::Refused;
}

GuardedCooling::GuardedCooling(const DeviceModel& model, CoolingDriver& driver, const WritePolicy& policy)
    : spec_(model.cooling), driver_(driver), policy_(policy)
{
    StartAt(std::nullopt);
}

void GuardedCooling::StartAt(std::optional<float> coolant_celsius)
{
    if(spec_)
    {
        const CoolingLevels levels = HandBackLevels(coolant_celsius, *spec_);
        pump_ = levels.pump_percent;
        fans_.assign(spec_->fan_channels, levels.fan_percent);
    }
}

Status GuardedCooling::Send()
{
    wrote_ = true;   // even a failed write may have reached the device

    const Status status = driver_.SetSpeeds(pump_, fans_);
    sent_ = (status == Status::Ok);
    return status;
}

Status GuardedCooling::SetPump(unsigned percent)
{
    if(!spec_ || spec_->pump_channels == 0 || !policy_.MayControl())
    {
        return Status::Refused;
    }

    const unsigned level = std::clamp<unsigned>(percent, spec_->pump_floor_percent, 100);
    if(sent_ && pump_ == level)
    {
        return Status::Ok;
    }

    pump_ = level;
    return Send();
}

Status GuardedCooling::SetFan(unsigned channel, unsigned percent)
{
    if(!spec_ || channel >= spec_->fan_channels || !policy_.MayControl())
    {
        return Status::Refused;
    }

    const unsigned level = std::clamp<unsigned>(percent, spec_->fan_floor_percent, 100);
    if(sent_ && fans_[channel] == level)
    {
        return Status::Ok;
    }

    fans_[channel] = level;
    return Send();
}

Status GuardedCooling::HandBackPump(std::optional<float> coolant_celsius)
{
    if(!spec_ || spec_->pump_channels == 0 || !wrote_)
    {
        return Status::Refused;
    }

    const unsigned level = HandBackLevels(coolant_celsius, *spec_).pump_percent;
    if(sent_ && pump_ == level)
    {
        return Status::Ok;
    }

    pump_ = level;
    return Send();
}

Status GuardedCooling::HandBackFan(unsigned channel, std::optional<float> coolant_celsius)
{
    if(!spec_ || channel >= spec_->fan_channels || !wrote_)
    {
        return Status::Refused;
    }

    const unsigned level = HandBackLevels(coolant_celsius, *spec_).fan_percent;
    if(sent_ && fans_[channel] == level)
    {
        return Status::Ok;
    }

    fans_[channel] = level;
    return Send();
}

void GuardedCooling::Resume(const CoolingLevels& left)
{
    pump_ = left.pump_percent;
    fans_.assign(fans_.size(), left.fan_percent);
    wrote_ = true;
    sent_  = true;
}

void GuardedCooling::LetGo()
{
    wrote_ = false;
    sent_  = false;
}

bool GuardedCooling::RunsAsSent(const CoolingReading& reading) const
{
    auto close = [](const std::optional<unsigned>& reported, unsigned level)
    {
        return !reported || (*reported + 1 >= level && *reported <= level + 1);
    };
    return !sent_ || (close(reading.pump_percent, pump_) && (fans_.empty() || close(reading.fan_percent, fans_[0])));
}

std::optional<CoolingReading> GuardedCooling::Read()
{
    if(!spec_ || !policy_.FirmwareTrusted())
    {
        return std::nullopt;
    }

    std::optional<CoolingReading> reading = driver_.Read();
    if(reading && reading->coolant_celsius && !PlausibleCoolant(*reading->coolant_celsius))
    {
        reading->coolant_celsius.reset();
    }

    if(reading && !wrote_)
    {
        StartAt(reading->coolant_celsius);
    }
    return reading;
}

} // namespace aio
