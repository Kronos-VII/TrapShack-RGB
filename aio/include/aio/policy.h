// The rules that keep a device safe. Drivers never decide these themselves.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "aio/driver.h"
#include "aio/types.h"

namespace aio
{

// Whether the program may write to one device. Two things must hold:
// the device reported a firmware its model trusts, and it is either Verified
// or the user switched on control of this device.
class WritePolicy
{
public:
    WritePolicy(Support tier, std::string firmware_prefix);

    void SetExperimentalOptIn(bool on) { opted_in_ = on; }
    bool OptedIn() const { return opted_in_; }

    // What the device answered when asked; nothing if it did not answer
    void SetFirmware(const std::optional<std::string>& firmware);
    bool FirmwareTrusted() const { return firmware_trusted_; }

    bool MayControl() const { return firmware_trusted_ && (tier_ == Support::Verified || opted_in_); }

private:
    Support     tier_;
    std::string firmware_prefix_;
    bool        opted_in_         = false;
    bool        firmware_trusted_ = false;
};

// What a pump and its fans run at once the program stops driving them. No
// cooler documents a command that hands control back to its own curve, so
// they are set by the coolant temperature: quiet up to 35 C (idle in a warm
// room), full speed from 45 C. With no reading, cooling comes first.
struct CoolingLevels
{
    unsigned pump_percent = 0;
    unsigned fan_percent  = 0;
};

// A sensor that is not working reads 0 or 255; no loop runs there
bool PlausibleCoolant(float celsius);

CoolingLevels HandBackLevels(std::optional<float> coolant_celsius, const CoolingSpec& spec);

// Warnings worth interrupting for, from the cooler's own readings. Each must
// last a while first, so a blip as the pump starts never raises one, and each
// clears the moment the reading is healthy again.
//   A pump reading 0 rpm for 10 s has stopped: the CPU is barely cooled.
//   Liquid at 55 C or more for 30 s: past what these loops are run at.
enum class CoolingAlert
{
    None,
    PumpStopped,
    LiquidHot,
};

class CoolingWatch
{
public:
    static constexpr std::chrono::seconds kPumpStoppedFor{10};
    static constexpr std::chrono::seconds kLiquidHotFor{30};
    static constexpr float                kHotLiquidCelsius = 55.0f;

    void         Feed(const CoolingReading& reading, Clock::time_point now);
    void         Clear();
    CoolingAlert Alert() const { return alert_; }

private:
    std::optional<Clock::time_point> stopped_since_;
    std::optional<Clock::time_point> hot_since_;
    CoolingAlert                     alert_ = CoolingAlert::None;
};

// Flash writes are the one thing that can leave a device stuck, so they need
// a fresh user confirmation each time and are never retried automatically.
// After a failure the gate stays locked until the user explicitly unlocks it.
class FlashGate
{
public:
    static constexpr std::chrono::seconds kConfirmationWindow{30};

    void Confirm(Clock::time_point now);
    bool TryBegin(Clock::time_point now);   // consumes the confirmation
    void RecordFailure();
    void Unlock();
    bool Locked() const { return locked_; }

private:
    std::optional<Clock::time_point> confirmed_at_;
    bool                             locked_ = false;
};

} // namespace aio
