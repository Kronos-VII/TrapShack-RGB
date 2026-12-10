// The Ryujin III driver: the screen's live framebuffer, the pump and the fan
// in the pump block. It only speaks the protocol. Safety rules (firmware
// check, opt-in, floors, frame pacing) live in the guarded wrappers.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <functional>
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
    Device(HidChannel& hid, BulkChannel* bulk, Pause pause);

    std::optional<std::string> ReadFirmware() override;

    Status PushFrame(const Frame& fitted) override;
    Status ShowBuiltIn() override;

    Status                        SetPump(unsigned percent) override;
    Status                        SetFan(unsigned channel, unsigned percent) override;
    std::optional<CoolingReading> Read() override;

private:
    std::optional<std::vector<uint8_t>> Ask(uint8_t request, uint8_t reply);
    Status                              Send(const std::vector<uint8_t>& report);
    std::optional<Duties>               ReadDuties();
    Status                              EnterFramebuffer();

    HidChannel&  hid_;
    BulkChannel* bulk_;
    Pause        pause_;
    bool         in_framebuffer_    = false;
    unsigned     frames_since_mode_ = 0;
};

} // namespace aio::ryujin3
