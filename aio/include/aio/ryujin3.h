// The Ryujin III driver: the screen's live framebuffer, the pump and the fan
// in the pump block. It only speaks the protocol. Safety rules (firmware
// check, opt-in, floors, frame pacing) live in the guarded wrappers.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <string>

#include "aio/driver.h"
#include "aio/ryujin3_protocol.h"
#include "aio/transport.h"

namespace aio::ryujin3
{

class Device : public FirmwareReader, public ScreenDriver, public CoolingDriver
{
public:
    using Pause = std::function<void(std::chrono::milliseconds)>;

    // The firmware needs short settling gaps between display commands; pause
    // supplies them (tests pass one that does nothing). bulk is null when the
    // panel's bulk interface could not be opened: frames are then refused.
    // Reading and setting speeds is fine from one thread while another pushes
    // a frame, which a stuck panel can hold up for seconds.
    Device(HidChannel* hid, BulkChannel* bulk, Pause pause);

    // The cooler was plugged in or opened again; null while it is not connected
    void Attach(HidChannel* hid, BulkChannel* bulk);

    std::optional<std::string> ReadFirmware() override;

    Status PushFrame(const Frame& fitted) override;
    Status ShowBuiltIn() override;

    Status                        SetSpeeds(unsigned pump_percent, const std::vector<unsigned>& fan_percents) override;
    std::optional<CoolingReading> Read() override;

private:
    std::optional<std::vector<uint8_t>> Ask(uint8_t request, uint8_t reply);
    Status                              Send(const std::vector<uint8_t>& report);
    std::optional<Duties>               ReadDuties();
    Status                              EnterFramebuffer();

    std::mutex   hid_mutex_;    // one command or question at a time
    HidChannel*  hid_;
    BulkChannel* bulk_;
    Pause        pause_;
    bool         in_framebuffer_    = false;
    unsigned     frames_since_mode_ = 0;
};

} // namespace aio::ryujin3
