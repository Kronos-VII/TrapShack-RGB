// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/ryujin3.h"

#include <utility>

namespace aio::ryujin3
{
namespace
{

constexpr int                       kAskAttempts   = 4;

// A Ryujin III answers in under 1 ms. Waiting long for one that does not would
// leave its screen without frames meanwhile.
constexpr std::chrono::milliseconds kAskTimeout{25};

constexpr std::chrono::milliseconds kSettle{50};
constexpr std::chrono::milliseconds kModeSettle{100};
constexpr std::chrono::milliseconds kFrameTimeout{5000};

// The firmware drops back to its own clip if a frame is late, so the mode is
// asserted again now and then while streaming (as killryujin does).
constexpr unsigned kFramesBetweenModeAsserts = 12;

} // namespace

Device::Device(HidChannel* hid, BulkChannel* bulk, Pause pause)
    : hid_(hid), bulk_(bulk), pause_(std::move(pause))
{
}

void Device::Attach(HidChannel* hid, BulkChannel* bulk)
{
    const std::lock_guard<std::mutex> lock(hid_mutex_);
    hid_            = hid;
    bulk_           = bulk;
    in_framebuffer_ = false;
}

std::optional<std::string> Device::ReadFirmware()
{
    const auto reply = Ask(kRequestFirmware, kReplyFirmware);
    return reply ? DecodeFirmware(*reply) : std::nullopt;
}

std::optional<std::vector<uint8_t>> Device::Ask(uint8_t request, uint8_t reply)
{
    const std::lock_guard<std::mutex> lock(hid_mutex_);
    if(hid_ == nullptr)
    {
        return std::nullopt;
    }

    hid_->Drain();
    if(!hid_->Write(Request(request)))
    {
        return std::nullopt;
    }

    // Other reports can arrive between the request and its reply
    for(int attempt = 0; attempt < kAskAttempts; attempt++)
    {
        std::optional<std::vector<uint8_t>> report = hid_->Read(kAskTimeout);
        if(report && report->size() > 1 && (*report)[1] == reply)
        {
            return report;
        }
    }

    return std::nullopt;
}

Status Device::Send(const std::vector<uint8_t>& report)
{
    const std::lock_guard<std::mutex> lock(hid_mutex_);
    return hid_ != nullptr && hid_->Write(report) ? Status::Ok : Status::Failed;
}

std::optional<Duties> Device::ReadDuties()
{
    const auto reply = Ask(kRequestDuty, kReplyDuty);
    return reply ? DecodeDuties(*reply) : std::nullopt;
}

Status Device::EnterFramebuffer()
{
    if(Send(Wake()) != Status::Ok)
    {
        return Status::Failed;
    }
    pause_(kSettle);

    if(Send(SwitchMode(kModeFramebuffer)) != Status::Ok)
    {
        return Status::Failed;
    }
    pause_(kModeSettle);

    in_framebuffer_    = true;
    frames_since_mode_ = 0;
    return Status::Ok;
}

Status Device::PushFrame(const Frame& fitted)
{
    const std::vector<uint8_t> pixels = ToBgr888(fitted);
    if(bulk_ == nullptr || pixels.size() != kFrameBytes)
    {
        return Status::Refused;
    }

    if(!in_framebuffer_)
    {
        if(EnterFramebuffer() != Status::Ok)
        {
            return Status::Failed;
        }
    }
    else if(frames_since_mode_ >= kFramesBetweenModeAsserts)
    {
        if(Send(SwitchMode(kModeFramebuffer)) != Status::Ok)
        {
            in_framebuffer_ = false;
            return Status::Failed;
        }
        frames_since_mode_ = 0;
    }

    if(!bulk_->Write(pixels, kFrameTimeout) || Send(FlushFramebuffer()) != Status::Ok)
    {
        in_framebuffer_ = false;    // start again from a clean mode switch
        return Status::Failed;
    }

    frames_since_mode_++;
    return Status::Ok;
}

Status Device::ShowBuiltIn()
{
    in_framebuffer_ = false;
    return Send(SwitchMode(kModeBuiltIn));
}

Status Device::SetSpeeds(unsigned pump_percent, const std::vector<unsigned>& fan_percents)
{
    if(fan_percents.size() != 1)
    {
        return Status::Refused;
    }

    return Send(SetDuties(static_cast<uint8_t>(pump_percent), static_cast<uint8_t>(fan_percents[0])));
}

std::optional<CoolingReading> Device::Read()
{
    const auto reply  = Ask(kRequestStatus, kReplyStatus);
    const auto status = reply ? DecodeStatus(*reply) : std::nullopt;
    if(!status)
    {
        return std::nullopt;
    }

    CoolingReading reading;
    reading.pump_rpm        = status->pump_rpm;
    reading.fan_rpm         = status->fan_rpm;
    reading.coolant_celsius = status->liquid_celsius;

    if(const std::optional<Duties> duties = ReadDuties())
    {
        reading.pump_percent = duties->pump_percent;
        reading.fan_percent  = duties->fan_percent;
    }
    return reading;
}

} // namespace aio::ryujin3
