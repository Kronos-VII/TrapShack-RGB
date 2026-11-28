/*---------------------------------------------------------*\
| LianLiWirelessDongle.h                                    |
|                                                           |
|   Owns the Lian Li wireless TX + RX USB dongles. Finds    |
|   bound devices, uploads looping animations to them and   |
|   quietly re-uploads if a device ever drops its effect    |
|   (for example after a power cut), so lighting survives   |
|   reboots without the app being open.                     |
|                                                           |
|   Protocol adapted from the lian-li-linux project (MIT,   |
|   github.com/sgtaziz/lian-li-linux).                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <set>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "LianLiWirelessEffects.h"
#include "LianLiWirelessProtocol.h"

struct libusb_context;
struct libusb_device_handle;

namespace LianLiWireless
{
    /*-----------------------------------------------------*\
    | A short user-facing note about the wireless receiver  |
    | (empty when everything is fine). Shown in the app.    |
    \*-----------------------------------------------------*/
    std::string GetStatusMessage();
    void        SetStatusMessage(const std::string& message);

    class Dongle
    {
    public:
        /*-------------------------------------------------*\
        | Opens the dongle pair, or returns the instance    |
        | that is already open. Returns nullptr when no     |
        | pair is connected or it cannot be used.           |
        \*-------------------------------------------------*/
        static std::shared_ptr<Dongle> Acquire();

        /*-----------------------------------------------------*\
        | The receiver if lighting detection already opened it; |
        | never opens USB itself (used by Fan Control)          |
        \*-----------------------------------------------------*/
        static std::shared_ptr<Dongle> Existing();

        ~Dongle();

        /*-------------------------------------------------*\
        | Devices bound to this dongle, polled for up to    |
        | settle_ms until the list stops changing           |
        \*-------------------------------------------------*/
        std::vector<DeviceInfo> DiscoverBoundDevices(unsigned int settle_ms);

        /*-------------------------------------------------*\
        | Queue an animation for a device. Only the newest  |
        | upload per device is kept, so rapid changes (for  |
        | example dragging the colour wheel) never pile up. |
        \*-------------------------------------------------*/
        void SetTarget(const Mac& mac, std::shared_ptr<RgbUpload> upload);

        Mac         GetMasterMac() const { return(master_mac); }
        std::string GetLocation() const;

        /*-------------------------------------------------*\
        | Devices that later appear (powered on, paired)    |
        | are reported through on_new_device. Detection     |
        | brackets its own scan so nothing is reported      |
        | twice.                                            |
        \*-------------------------------------------------*/
        void SetCallbacks(std::function<void(const DeviceInfo&)> on_new_device,
                          std::function<void(const Mac&)>        on_unpaired,
                          std::function<void()>                  on_changed);
        void BeginDetection();
        void EndDetection(const std::vector<DeviceInfo>& reported);

        /*-------------------------------------------------*\
        | Pairing                                           |
        \*-------------------------------------------------*/
        enum PairState
        {
            PAIR_STATE_PAIRED,          /* paired to this PC            */
            PAIR_STATE_AVAILABLE,       /* not paired, or its PC is off */
            PAIR_STATE_OTHER_PC,        /* paired to a PC that is on    */
        };

        struct Nearby
        {
            DeviceInfo  info;
            PairState   state;
        };

        struct Snapshot
        {
            std::vector<Nearby> nearby;
            bool                busy            = false;
            int                 result_id       = 0;
            bool                result_ok       = false;
            std::string         result_message;
        };

        /*-----------------------------------------------------*\
        | Fan speed (TrapShack Fan Control). A speed is resent  |
        | every second while it is wanted; if the fan engine    |
        | stops asking for 10 s the fans are handed back.       |
        \*-----------------------------------------------------*/
        std::vector<DeviceInfo> GetFanDevices();
        void     SetFanSpeed(const Mac& mac, unsigned int fan_percent, unsigned int pump_percent);
        void     ReleaseFans(const Mac& mac);

        void     QueueCommand(int id, bool pair, const Mac& mac);
        void     WatchClosely(unsigned int seconds);
        Snapshot GetSnapshot();

    private:
        Dongle();

        bool Open();
        void Close();
        bool DiscoverMaster(unsigned int budget_ms);

        bool Write(libusb_device_handle* dev, bool interrupt, const uint8_t* data, size_t size, unsigned int timeout_ms);
        int  Read(libusb_device_handle* dev, bool interrupt, uint8_t* data, size_t size, unsigned int timeout_ms);
        void Flush(libusb_device_handle* dev, bool interrupt);

        bool Poll(std::vector<DeviceInfo>& devices, std::vector<Mac>& masters);
        bool PollAndRecord();
        bool DoBind(const Mac& mac, bool pair, std::string& message);
        bool SendSaveConfig();
        PairState StateOf(const DeviceInfo& info, std::chrono::steady_clock::time_point now);
        void ProcessCommands();
        void CheckForNewDevices(std::vector<DeviceInfo>& fresh);
        bool UpdateSnapshot();
        bool SendRfFrame(uint8_t channel, uint8_t rx_target, const uint8_t* rf_data);
        bool SendUpload(const DeviceInfo& device, const RgbUpload& upload);
        bool SendMbSyncOff(const DeviceInfo& device);
        bool SendFanPwm(const DeviceInfo& device, const std::array<uint8_t, 4>& pwm);

        void WorkerThread();

        /*-------------------------------------------------*\
        | USB state (guarded by usb_mutex)                  |
        \*-------------------------------------------------*/
        std::mutex              usb_mutex;
        libusb_context*         context         = nullptr;
        libusb_device_handle*   tx              = nullptr;
        libusb_device_handle*   rx              = nullptr;
        bool                    tx_interrupt    = false;
        bool                    rx_interrupt    = false;
        uint8_t                 rx_pages        = 1;
        Mac                     master_mac      = {};
        uint8_t                 master_channel  = 8;
        std::string             tx_path;

        /*-------------------------------------------------*\
        | RF pacing: a device that hears another frame too  |
        | soon can latch the wrong bytes                    |
        \*-------------------------------------------------*/
        Mac                     last_target     = {};
        uint8_t                 last_opcode     = 0;
        std::chrono::steady_clock::time_point last_sent;

        /*-------------------------------------------------*\
        | Worker state (guarded by state_mutex)             |
        \*-------------------------------------------------*/
        struct Target
        {
            std::shared_ptr<RgbUpload>              upload;
            bool                                    fresh       = true;
            bool                                    confirmed   = false;
            unsigned int                            attempts    = 0;
            std::chrono::steady_clock::time_point   next_try;
        };

        struct Seen
        {
            DeviceInfo                              info;
            std::chrono::steady_clock::time_point   when;
        };

        std::mutex              state_mutex;
        std::condition_variable state_cv;
        std::map<Mac, Target>   targets;

        struct FanTarget
        {
            unsigned int                            fan_percent     = 50;
            unsigned int                            pump_percent    = 100;
            bool                                    release         = false;
            bool                                    dirty           = true;
            std::chrono::steady_clock::time_point   last_sent;
            std::chrono::steady_clock::time_point   last_request;
        };

        std::map<Mac, FanTarget> fan_targets;
        std::map<Mac, Seen>     seen;
        std::map<Mac, uint8_t>  sync_seq;
        std::vector<Mac>        poll_order;
        std::map<Mac, std::chrono::steady_clock::time_point> masters_seen;
        std::map<Mac, unsigned int> bound_sightings;
        std::set<Mac>           announced;
        bool                    detecting       = false;

        struct Command
        {
            int     id;
            bool    pair;
            Mac     mac;
        };

        std::deque<Command>     commands;
        std::chrono::steady_clock::time_point watch_until;
        Snapshot                snapshot;

        std::function<void(const DeviceInfo&)> on_new_device;
        std::function<void(const Mac&)>        on_unpaired;
        std::function<void()>                  on_changed;

        bool                    running         = false;
        std::thread             worker;

        static std::mutex       instance_mutex;
        static std::weak_ptr<Dongle> instance;
    };
}
