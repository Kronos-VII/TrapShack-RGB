/*---------------------------------------------------------*\
| TrapShackUniHubFans.h                                     |
|                                                           |
|   Fan speeds for wired Lian Li UNI HUBs: the first UNI   |
|   HUB (7750), SL, SL Redragon, AL, SL V2, AL V2 and       |
|   SL-Infinity (0CF2:A100-A106). Uses its own              |
|   handle to the hub's control interface; lighting keeps   |
|   its own, and each command is a single HID report.       |
|                                                           |
|   Protocol (report 0xE0):                                 |
|     E0 10 <mode> <ch bits>   manual or motherboard PWM    |
|     E0 20+ch 00 <speed>      manual speed                 |
|     input report E0          RPM, 2 bytes per channel     |
|   (as documented by uni-sync, MIT, and liquidctl)         |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <array>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>
#include "TrapShackFanRegistry.h"

struct hid_device_;

namespace TrapShackUniHub
{
    enum Model
    {
        MODEL_SL,           /* A100, A106, 7750 */
        MODEL_AL,           /* A101        */
        MODEL_SL_INF,       /* A102        */
        MODEL_V2,           /* A103-A105   */
    };

    /*-----------------------------------------------------*\
    | Pure protocol helpers (tested without hardware)       |
    \*-----------------------------------------------------*/
    bool                        ModelFromPid(unsigned short pid, Model& model);
    unsigned char               ModeCommand(Model model);
    unsigned char               SpeedByte(Model model, unsigned int percent);
    std::array<unsigned char, 4> ManualCommand(Model model, unsigned int channel);
    std::array<unsigned char, 4> PwmSyncCommand(Model model, unsigned int channel);
    std::array<unsigned char, 4> SpeedCommand(Model model, unsigned int channel, unsigned int percent);
    int                         RpmFromReport(Model model, const unsigned char* report, unsigned int channel);

    class Hub : public TrapShackFanProvider
    {
    public:
        Hub(hid_device_* dev, Model model, const std::string& serial, const std::string& path, const std::string& name);
        ~Hub();

        const std::string&                  Path() const { return(path); }

        std::vector<TrapShackFanChannel>    FanChannels() override;
        void                                SetFanPercent(const std::string& id, unsigned int percent) override;
        void                                ReleaseFan(const std::string& id) override;

    private:
        int                                 ChannelFromId(const std::string& id) const;
        bool                                Send(const std::array<unsigned char, 4>& command);

        std::mutex                          mutex;
        hid_device_*                        dev;
        Model                               model;
        std::string                         serial;
        std::string                         path;
        std::string                         name;
        int                                 wanted[4]   = { -1, -1, -1, -1 };
        bool                                manual[4]   = { false, false, false, false };
        bool                                present[4]  = { false, false, false, false };
        int                                 last_rpm[4] = { -1, -1, -1, -1 };
        bool                                feature_refused = false;
        std::vector<TrapShackFanChannel>    cache;
        std::chrono::steady_clock::time_point cache_time;
    };

    /*-----------------------------------------------------*\
    | Find hubs (again): adds new ones, drops unplugged     |
    \*-----------------------------------------------------*/
    void                        Rescan();
    void                        CloseAll();
}
