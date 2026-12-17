// The only way the rest of the program talks to a device. Wraps a driver and
// applies the safety policy, so no driver can be called around it.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <optional>
#include <vector>

#include "aio/driver.h"
#include "aio/policy.h"

namespace aio
{

class GuardedScreen
{
public:
    // flash is null for devices whose flash storage is not supported
    GuardedScreen(const DeviceModel& model, ScreenDriver& driver, const WritePolicy& policy, FlashWriter* flash = nullptr);

    FlashGate& Gate() { return gate_; }

    // Frames that come sooner than the panel's minimum interval are dropped
    // (Refused) before any work is done on them. The last frame shown is
    // kept, so Repeat() can put it back once something else took the panel.
    Status Show(const Frame& image, Fit fit, Clock::time_point now);
    Status Repeat(Clock::time_point now);
    bool   Showing() const { return current_.has_value(); }
    bool   StillShowing()  { return current_ && driver_.StillShowing(); }

    Status Store(const std::vector<Frame>& images, Fit fit, std::chrono::milliseconds frame_time, Clock::time_point now);
    Status ShowBuiltIn();   // the recovery path: allowed whenever the device may be controlled
    Status SwitchOff();
    Status RestoreStandby();

private:
    bool   MayShow(Clock::time_point now) const;
    Status Push(Clock::time_point now);

    std::optional<ScreenSpec>        spec_;
    ScreenDriver&                    driver_;
    FlashWriter*                     flash_;
    const WritePolicy&               policy_;
    FlashGate                        gate_;
    std::optional<Clock::time_point> last_pushed_;
    std::optional<Frame>             current_;
};

class GuardedCooling
{
public:
    GuardedCooling(const DeviceModel& model, CoolingDriver& driver, const WritePolicy& policy);

    // Lifted to the channel's floor. A cooler's channels are written together:
    // one nobody set yet runs at its hand-back level from then on.
    Status SetPump(unsigned percent);
    Status SetFan(unsigned channel, unsigned percent);

    // Stop driving a channel and leave it at HandBackLevels(). Only after the
    // program has written to this cooler: one it never touched stays as the
    // firmware runs it. Allowed even after control was switched off, as it is
    // the safe direction. Calling again with a new coolant reading moves the
    // level; an unchanged level sends nothing.
    Status HandBackPump(std::optional<float> coolant_celsius);
    Status HandBackFan(unsigned channel, std::optional<float> coolant_celsius);

    // The cooler was connected again, or runs at something else: the speeds
    // are sent again, even unchanged ones
    void   Forget() { sent_ = false; }

    // A restarted program carries on with a cooler it left at these levels
    void          Resume(const CoolingLevels& left);
    CoolingLevels Levels() const { return {pump_, fans_.empty() ? 0 : fans_[0]}; }

    // Another program runs this cooler now: nothing more is sent to it
    void   LetGo();

    // Does the cooler report the speeds it was last sent? Give or take the
    // one percent it rounds by; a speed it does not report counts as right.
    bool   RunsAsSent(const CoolingReading& reading) const;

    // Only from a device with trusted firmware; an impossible coolant
    // temperature counts as no reading
    std::optional<CoolingReading> Read();

private:
    void   StartAt(std::optional<float> coolant_celsius);
    Status Send();

    std::optional<CoolingSpec> spec_;
    CoolingDriver&             driver_;
    const WritePolicy&         policy_;
    bool                       wrote_ = false;  // the program took this cooler over
    bool                       sent_  = false;  // the cooler has the speeds below
    unsigned                   pump_  = 0;
    std::vector<unsigned>      fans_;
};

} // namespace aio
