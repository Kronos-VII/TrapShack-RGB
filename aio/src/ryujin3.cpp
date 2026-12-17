// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/ryujin3.h"

#include <algorithm>

namespace aio::ryujin3
{
namespace
{

// A Ryujin III answers most questions in under 1 ms. It is listened to in
// short turns, so setting the pump never waits long for a screen.
constexpr std::chrono::milliseconds kTurn{25};
constexpr int                       kAskSilences   = 4;     // 100 ms
constexpr int                       kFrameSilences = 12;    // 300 ms: a frame is on the glass within 30
constexpr int                       kMostReports   = 64;    // never listen to unrelated ones for ever

constexpr std::chrono::milliseconds kBulkTimeout{1000};
constexpr std::chrono::milliseconds kSpeedsWait{150};      // for the frame on its way: pump and fan matter more

} // namespace

Device::Device(HidChannel* hid, BulkChannel* bulk)
    : hid_(hid), bulk_(bulk)
{
}

void Device::Attach(HidChannel* hid, BulkChannel* bulk)
{
    const std::lock_guard<std::mutex> lock(hid_mutex_);
    hid_  = hid;
    bulk_ = bulk;
    live_ = false;
}

template<typename T>
std::optional<T> Device::Await(std::optional<T> (*decode)(const Report&), int silences)
{
    for(int seen = 0; seen < kMostReports && silences > 0; seen++)
    {
        const std::lock_guard<std::mutex> lock(hid_mutex_);
        if(hid_ == nullptr)
        {
            return std::nullopt;
        }

        // Other reports can arrive before the one waited for
        const std::optional<Report> report = hid_->Read(kTurn);
        if(!report)
        {
            silences--;
        }
        else if(const std::optional<T> found = decode(*report))
        {
            return found;
        }
    }

    return std::nullopt;
}

template<typename T>
std::optional<T> Device::Ask(uint8_t request, std::optional<T> (*decode)(const Report&))
{
    Drain();
    return Send(Request(request)) == Status::Ok ? Await(decode, kAskSilences) : std::nullopt;
}

void Device::Drain()
{
    const std::lock_guard<std::mutex> lock(hid_mutex_);
    if(hid_ != nullptr)
    {
        hid_->Drain();
    }
}

Status Device::Send(const Report& report)
{
    const std::lock_guard<std::mutex> lock(hid_mutex_);
    return hid_ != nullptr && hid_->Write(report) ? Status::Ok : Status::Failed;
}

std::optional<std::string> Device::ReadFirmware()
{
    const std::optional<std::string> firmware = Ask(kRequestFirmware, DecodeFirmware);
    if(firmware)
    {
        layout_ = LayoutOf(*firmware);
    }
    return firmware;
}

Status Device::PushFrame(const Frame& fitted)
{
    const Report pixels = ToBgr888(fitted);
    if(bulk_ == nullptr || pixels.size() != kFrameBytes)
    {
        return Status::Refused;
    }

    {
        const std::lock_guard<std::mutex> lock(speeds_mutex_);
        framing_ = true;
    }

    // After a failure the next frame starts again from the mode switch
    live_ = (live_ || GoLive(pixels)) && PushLive(pixels);

    {
        const std::lock_guard<std::mutex> lock(speeds_mutex_);
        framing_ = false;
        if(speeds_)
        {
            speeds_status_ = Send(*speeds_);
            speeds_.reset();
        }
    }
    speeds_sent_.notify_all();
    return live_ ? Status::Ok : Status::Failed;
}

bool Device::Switch(const ScreenItem& item)
{
    Drain();
    return Send(ShowItem(item)) == Status::Ok && Await(DecodeShowItem, kFrameSilences).has_value();
}

bool Device::Remember()
{
    const std::optional<ScreenItem> item = Ask(kRequestItem, DecodeItem);
    if(!item || *item == kLive)
    {
        return false;
    }

    if(*item != kOff)
    {
        before_ = *item;
    }
    return true;
}

bool Device::GoLive(const Report& pixels)
{
    // Still live from a frame that went wrong, here or in a program that ended
    // badly: it takes no more pixels, and asking for live mode again starts
    // nothing. Its own display in between does
    if(!Remember() && !Switch(before_))
    {
        return false;
    }

    return Switch(kLive)
        && bulk_->Write(pixels, kBulkTimeout)       // starts the transfer, and is not shown
        && Announce();
}

bool Device::PushLive(const Report& pixels)
{
    Drain();
    return bulk_->Write(pixels, kBulkTimeout) && Await(DecodeFrameShown, kFrameSilences) && Announce();
}

bool Device::Announce()
{
    return Send(AnnounceFrame()) == Status::Ok && Await(DecodeAnnounce, kFrameSilences).value_or(false);
}

bool Device::StillShowing()
{
    if(live_)
    {
        const std::optional<ScreenItem> item = Ask(kRequestItem, DecodeItem);
        live_ = !item || (*item)[0] == kLive[0];
    }
    return live_;
}

Status Device::ShowBuiltIn()
{
    live_ = false;
    return Send(ShowItem(before_));
}

Status Device::SwitchOff()
{
    if(!live_)
    {
        Remember();
    }
    live_ = false;

    const bool stays_dark = Keep(kStandbyOff);
    return Switch(kOff) && stays_dark ? Status::Ok : Status::Failed;
}

Status Device::RestoreStandby()
{
    if(!standby_)
    {
        return Status::Ok;
    }

    live_ = false;      // the next frame starts from the mode switch again
    if(!Keep(*standby_))
    {
        return Status::Failed;
    }
    standby_.reset();
    return Status::Ok;
}

bool Device::Keep(const Standby& standby)
{
    const std::optional<Report> display = layout_ ? Ask(kRequestDisplay, DecodeDisplay) : std::nullopt;
    if(!display)
    {
        return false;
    }

    const Standby now = DecodeStandby(*display, *layout_);
    if(now == standby)
    {
        return true;
    }

    const std::optional<Report> set = SetStandby(*display, *layout_, standby);
    if(!set || Send(*set) != Status::Ok || !Await(DecodeDisplaySet, kFrameSilences))
    {
        return false;
    }

    const std::optional<Report> kept = Ask(kRequestDisplay, DecodeDisplay);
    if(!kept || !(DecodeStandby(*kept, *layout_) == standby))
    {
        return false;
    }

    if(standby == kStandbyOff)
    {
        standby_ = now;
    }
    return true;
}

std::vector<uint8_t> Device::OwnStandby() const
{
    return standby_ ? std::vector<uint8_t>{standby_->brightness, standby_->kind} : std::vector<uint8_t>{};
}

void Device::SetOwnStandby(const std::vector<uint8_t>& standby)
{
    // A percentage, and a display of its own
    if(standby.size() == 2 && standby[0] <= 100 && standby[1] != kOff[0] && standby[1] != kLive[0])
    {
        standby_ = Standby{standby[0], standby[1]};
    }
}

void Device::SetOwnDisplay(const std::vector<uint8_t>& display)
{
    ScreenItem item = kOff;
    if(display.size() == item.size())
    {
        std::copy(display.begin(), display.end(), item.begin());
    }
    if(item[0] != kOff[0] && item[0] != kLive[0])
    {
        before_ = item;
    }
}

Status Device::SetSpeeds(unsigned pump_percent, const std::vector<unsigned>& fan_percents)
{
    if(fan_percents.size() != 1)
    {
        return Status::Refused;
    }

    const Report report = SetDuties(static_cast<uint8_t>(pump_percent), static_cast<uint8_t>(fan_percents[0]));

    std::unique_lock<std::mutex> lock(speeds_mutex_);
    if(framing_)
    {
        speeds_ = report;
        if(speeds_sent_.wait_for(lock, kSpeedsWait, [this]() { return !speeds_; }))
        {
            return speeds_status_;
        }
        speeds_.reset();
    }
    return Send(report);
}

std::optional<CoolingReading> Device::Read()
{
    const std::optional<Sensors> status = Ask(kRequestStatus, DecodeStatus);
    if(!status)
    {
        return std::nullopt;
    }

    CoolingReading reading;
    reading.pump_rpm        = status->pump_rpm;
    reading.fan_rpm         = status->fan_rpm;
    reading.coolant_celsius = status->liquid_celsius;

    if(const std::optional<Duties> duties = Ask(kRequestDuty, DecodeDuties))
    {
        reading.pump_percent = duties->pump_percent;
        reading.fan_percent  = duties->fan_percent;
    }
    return reading;
}

} // namespace aio::ryujin3
