// The Ryujin III driver: the screen's live framebuffer, the pump and the fan
// in the pump block. It only speaks the protocol. Safety rules (firmware
// check, opt-in, floors, frame pacing) live in the guarded wrappers.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>

#include "aio/driver.h"
#include "aio/ryujin3_protocol.h"
#include "aio/transport.h"

namespace aio::ryujin3
{

class Device : public Driver
{
public:
    // bulk is null when the panel's bulk interface could not be opened: frames
    // are then refused. Setting speeds is fine from one thread while another
    // pushes a frame: the command goes out right after it, so it never lands in
    // the middle of one, and does not wait long for a stuck panel either.
    Device(HidChannel* hid, BulkChannel* bulk);

    // The cooler was plugged in or opened again; null while it is not connected
    void Attach(HidChannel* hid, BulkChannel* bulk) override;

    std::optional<std::string> ReadFirmware() override;

    Status PushFrame(const Frame& fitted) override;
    Status ShowBuiltIn() override;
    Status SwitchOff() override;
    Status RestoreStandby() override;
    bool   StillShowing() override;

    Status                        SetSpeeds(unsigned pump_percent, const std::vector<unsigned>& fan_percents) override;
    std::optional<CoolingReading> Read() override;

    std::vector<uint8_t> OwnDisplay() const override { return {before_.begin(), before_.end()}; }
    void                 SetOwnDisplay(const std::vector<uint8_t>& display) override;
    std::vector<uint8_t> OwnStandby() const override;
    void                 SetOwnStandby(const std::vector<uint8_t>& standby) override;

private:
    using Report = std::vector<uint8_t>;

    // The first report that decodes; nothing once the cooler stays silent
    template<typename T>
    std::optional<T> Await(std::optional<T> (*decode)(const Report&), int silences);
    template<typename T>
    std::optional<T> Ask(uint8_t request, std::optional<T> (*decode)(const Report&));

    void   Drain();
    Status Send(const Report& report);
    bool   Switch(const ScreenItem& item);      // and wait until it did
    bool   Remember();                          // what it shows, if that is a display of its own; false: in live mode, or no answer
    bool   GoLive(const Report& pixels);
    bool   PushLive(const Report& pixels);
    bool   Announce();
    bool   Keep(const Standby& standby);        // what it shows with the PC off: set if need be, and looked up again

    std::mutex   hid_mutex_;    // one read or write at a time

    std::mutex              speeds_mutex_;
    std::condition_variable speeds_sent_;
    bool                    framing_       = false;     // a frame is on its way
    std::optional<Report>   speeds_;                    // to go out after it
    Status                  speeds_status_ = Status::Ok;

    HidChannel*  hid_;
    BulkChannel* bulk_;
    bool         live_   = false;       // in live mode, and the next frame is announced
    ScreenItem   before_ = kRogClip;    // what the screen showed before the first frame

    std::optional<DisplayLayout> layout_;       // of the firmware it last told; nothing: not known
    std::optional<Standby>       standby_;      // what it showed with the PC off, until that was switched off
};

} // namespace aio::ryujin3
