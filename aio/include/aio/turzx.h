// The Turzx (Turing) 8.8" USB screen, hardware revision 1.x: a plain USB
// device that takes JPEG pictures. The commands are facts documented by
// turing-smart-screen-python (https://github.com/mathoudebine/turing-smart-screen-python,
// GPL-3.0, library/lcd/lcd_comm_turing_usb.py); none of its code is used.
//
// A command is 500 bytes: its number, 1A 6D at 2, the time of day in ms at 4
// (low byte first) and what it needs from 8 on. Wrapped in DES-CBC it fills
// 504 bytes of a 512 byte packet that ends in A1 1A. A picture follows its
// command as it is. The screen answers every command with one packet. Nothing
// here writes to its storage or changes its saved settings.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <functional>

#include "aio/des.h"
#include "aio/driver.h"
#include "aio/registry.h"
#include "aio/transport.h"

namespace aio::turzx
{

constexpr uint8_t kCommandSync = 10;
constexpr uint8_t kCommandJpeg = 101;

constexpr DesKey kKey{'s', 'l', 'v', '3', 't', 'u', 'z', 'x'};     // also where its chaining starts
constexpr size_t kMostPictureBytes = 1024 * 1024;                   // more and it times out

std::vector<uint8_t> Command(uint8_t command, uint32_t time_of_day_ms, uint32_t value = 0);

void RegisterModels(Registry& registry);

// A baseline JPEG, quality 1 to 100; empty when it could not be made
using JpegEncoder = std::function<std::vector<uint8_t>(const Frame& frame, int quality)>;

class Device : public Driver
{
public:
    explicit Device(JpegEncoder jpeg);

    void Attach(HidChannel* hid, BulkChannel* bulk) override;

    // What it calls itself over USB: nothing is sent to it
    std::optional<std::string> ReadFirmware() override;

    Status PushFrame(const Frame& fitted) override;
    Status ShowBuiltIn() override;      // black: no command brings its own display back
    Status SwitchOff() override { return ShowBuiltIn(); }
    bool   StillShowing() override { return true; }     // it has no way to say

private:
    bool Send(const std::vector<uint8_t>& packet);

    JpegEncoder  jpeg_;
    BulkChannel* bulk_    = nullptr;
    bool         greeted_ = false;
};

} // namespace aio::turzx
