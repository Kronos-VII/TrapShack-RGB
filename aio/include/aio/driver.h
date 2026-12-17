// What a device driver implements. Drivers only speak the device's protocol;
// every safety decision lives in the guarded wrappers (guarded.h).
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include "aio/frame.h"
#include "aio/types.h"

namespace aio
{

// Every device can say which firmware it runs. Reading it writes nothing
// that changes the device.
class FirmwareReader
{
public:
    virtual ~FirmwareReader() = default;

    virtual std::optional<std::string> ReadFirmware() = 0;
};

// Receives images already fitted to the panel's exact size.
class ScreenDriver
{
public:
    virtual ~ScreenDriver() = default;

    virtual Status PushFrame(const Frame& fitted) = 0;
    virtual Status ShowBuiltIn() = 0;   // return the panel to its own built-in display

    // Dark until the next frame or ShowBuiltIn, also while the PC is off. A
    // panel that shows something by itself then is told not to, and to do so
    // again by RestoreStandby
    virtual Status SwitchOff() = 0;
    virtual Status RestoreStandby() { return Status::Ok; }

    // False once something else took the panel since the last frame. True
    // when the device does not say.
    virtual bool   StillShowing() = 0;
};

// Only for devices whose flash storage is supported. A driver that cannot do
// this simply does not implement it.
class FlashWriter
{
public:
    virtual ~FlashWriter() = default;

    virtual Status StoreToFlash(const std::vector<Frame>& fitted, std::chrono::milliseconds frame_time) = 0;
};

struct CoolingReading
{
    std::optional<int>      pump_rpm;
    std::optional<int>      fan_rpm;
    std::optional<float>    coolant_celsius;
    std::optional<unsigned> pump_percent;
    std::optional<unsigned> fan_percent;
};

class CoolingDriver
{
public:
    virtual ~CoolingDriver() = default;

    // Always every channel at once: coolers take them in one command, so a
    // driver that only knew about one would have to guess at the others
    virtual Status                        SetSpeeds(unsigned pump_percent, const std::vector<unsigned>& fan_percents) = 0;
    virtual std::optional<CoolingReading> Read() = 0;
};

// Everything one device can do. A screen without a pump leaves the cooling as it is.
class HidChannel;
class BulkChannel;

class Driver : public FirmwareReader, public ScreenDriver, public CoolingDriver
{
public:
    // Plugged in or opened again; null while it is not connected
    virtual void Attach(HidChannel* hid, BulkChannel* bulk) = 0;

    // Which built-in display it goes back to, to be kept while the PC is off.
    // Only the driver knows what is in it; empty: it has no choice of them
    virtual std::vector<uint8_t> OwnDisplay() const { return {}; }
    virtual void                 SetOwnDisplay(const std::vector<uint8_t>&) {}

    // The same for what it showed with the PC off, for as long as SwitchOff
    // has that off; empty: nothing to restore
    virtual std::vector<uint8_t> OwnStandby() const { return {}; }
    virtual void                 SetOwnStandby(const std::vector<uint8_t>&) {}

    Status                        SetSpeeds(unsigned, const std::vector<unsigned>&) override { return Status::Refused; }
    std::optional<CoolingReading> Read() override { return std::nullopt; }
};

} // namespace aio
