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
    // kept, so Repeat() can send it again for panels that need a steady feed.
    Status Show(const Frame& image, Fit fit, Clock::time_point now);
    Status Repeat(Clock::time_point now);
    bool   Showing() const { return current_.has_value(); }

    Status Store(const std::vector<Frame>& images, Fit fit, std::chrono::milliseconds frame_time, Clock::time_point now);
    Status ShowBuiltIn();   // the recovery path: allowed whenever the device may be controlled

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

    Status SetPump(unsigned percent);                   // lifted to the pump's floor
    Status SetFan(unsigned channel, unsigned percent);  // lifted to the fan's floor

    // Stop driving a channel and leave it at HandBackLevels(). Only after the
    // program has written to this cooler: one it never touched stays as the
    // firmware runs it. Allowed even after control was switched off, as it is
    // the safe direction. Calling again with a new coolant reading moves the
    // level; an unchanged level sends nothing.
    Status HandBackPump(std::optional<float> coolant_celsius);
    Status HandBackFan(unsigned channel, std::optional<float> coolant_celsius);
    bool   Wrote() const { return wrote_; }

    std::optional<CoolingReading> Read();   // only from a device with trusted firmware

private:
    std::optional<CoolingSpec>           spec_;
    CoolingDriver&                       driver_;
    const WritePolicy&                   policy_;
    bool                                 wrote_ = false;
    std::optional<unsigned>              pump_handed_back_;
    std::vector<std::optional<unsigned>> fans_handed_back_;
};

} // namespace aio
