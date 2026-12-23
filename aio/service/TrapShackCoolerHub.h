/*---------------------------------------------------------*\
| TrapShackCoolerHub.h                                      |
|                                                           |
|   Runs the AIO coolers and screens inside the background  |
|   service. It is the only thing that talks to them (one   |
|   owner per device, so no replies get crossed), and it    |
|   only reaches them through the guarded wrappers.         |
|                                                           |
|   The app asks for what it wants over a local pipe        |
|   (Handle), Fan Control drives pumps and fans through the |
|   fan registry, and the screen player process sends live  |
|   faces and GIF frames (PlayerFrame).                     |
|                                                           |
|   Free of Windows, so it is tested with fake devices.     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <chrono>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "aio/guarded.h"
#include "aio/registry.h"
#include "aio/transport.h"
#include "TrapShackFanRegistry.h"

namespace aio
{

/*---------------------------------------------------------*\
| A known cooler found on the system, not opened yet        |
\*---------------------------------------------------------*/
struct Candidate
{
    std::string key;        /* stable for this unit, safe in a file name */
    UsbId       id;
    std::string place;      /* what Platform::Open needs */
};

struct Ports
{
    std::unique_ptr<HidChannel>  hid;       /* null: a screen that has none */
    std::unique_ptr<BulkChannel> bulk;      /* null: the screen's bulk interface could not be opened */
};

class Platform
{
public:
    virtual                         ~Platform() = default;

    virtual std::vector<Candidate>  Scan(const Registry& known) = 0;
    virtual std::optional<Ports>    Open(const Candidate& candidate) = 0;   /* nothing: what it is run through would not open */
    virtual std::vector<uint8_t>    Jpeg(const Frame& frame, int quality) = 0;  /* called from any thread */
    virtual void                    Pause(std::chrono::milliseconds time) = 0;
    virtual Clock::time_point       Now() = 0;
};

/*---------------------------------------------------------*\
| From Fan Control, for the faces; nothing: no reading      |
\*---------------------------------------------------------*/
struct Temperatures
{
    std::optional<double> cpu;
    std::optional<double> gpu;
    std::optional<double> cpu_load = std::nullopt;      /* percent */
    std::optional<double> gpu_load = std::nullopt;
};

class CoolerHub : public TrapShackFanProvider
{
public:
    /*-----------------------------------------------------*\
    | Settings and pictures are kept in folder              |
    \*-----------------------------------------------------*/
    CoolerHub(Platform& platform, std::filesystem::path folder);
    ~CoolerHub() override;

    /*-----------------------------------------------------*\
    | One thread calls these four. Everything else may be   |
    | called from any thread, and never waits for a screen. |
    \*-----------------------------------------------------*/
    void                                Rescan();   /* coolers plugged in or out */
    void                                Tick();     /* readings, screens, retries: call every 100 ms */
    /* Both are false when a screen that should be off did not take it */
    bool                                Sleep();    /* the PC goes to sleep: screens off. The next Tick brings them back */
    bool                                Close(bool pc_off = false);     /* hand everything back before the service stops */

    std::string                         Handle(const std::string& request);

    /*-----------------------------------------------------*\
    | The screen player: what it should draw (one JSON line,|
    | a second while it is wanted) and its frames           |
    \*-----------------------------------------------------*/
    bool                                PlayerWanted();
    std::string                         PlayerScript(const Temperatures& temperatures);
    void                                PlayerFrame(const std::string& key, Frame frame);

    /*-----------------------------------------------------*\
    | Fan Control                                           |
    \*-----------------------------------------------------*/
    std::vector<TrapShackFanChannel>    FanChannels() override;
    void                                SetFanPercent(const std::string& id, unsigned int percent) override;
    void                                ReleaseFan(const std::string& id) override;

    /*-----------------------------------------------------*\
    | Is Armoury Crate to keep away from a cooler of ours?  |
    \*-----------------------------------------------------*/
    bool                                ArmouryPaused();

    /* While it is paused: may its own service ask ASUS for new versions now? */
    bool                                AsusChecking();
    void                                AsusAnswered();

private:
    struct Cooler;

    Cooler*                             Find(const std::string& key);
    void                                Open(Cooler& cooler);
    void                                Restore(Cooler& cooler);
    void                                Lose(Cooler& cooler);
    void                                Release(Cooler& cooler, std::unique_lock<std::mutex>& lock);
    void                                Identify(Cooler& cooler, Clock::time_point now);
    void                                ReadCooler(Cooler& cooler, Clock::time_point now);
    void                                Feed(Cooler& cooler, std::unique_lock<std::mutex>& lock);
    std::string                         Answer(const std::string& request);
    std::string                         ShowPicture(Cooler& cooler, Frame frame);
    std::string                         PlayGif(Cooler& cooler, const std::vector<uint8_t>& data, const std::string& fit);
    std::string                         PutBehind(Cooler& cooler, const std::vector<uint8_t>& data);

    /*-----------------------------------------------------*\
    | Copies for profiles, under the name the app gave them:|
    | the picture or GIF on a screen, or behind its layout  |
    \*-----------------------------------------------------*/
    std::filesystem::path               KeptPath(const std::string& name, const char* kind) const;
    std::string                         Keep(const Cooler& cooler, const std::string& name);
    std::string                         Recall(Cooler& cooler, const std::string& name);
    std::string                         Drop(const std::string& name);
    void                                WatchSpeeds(Cooler& cooler);
    bool                                HandBack(Cooler& cooler, std::optional<float> coolant);
    bool                                SwitchOff(Cooler& cooler);
    void                                SetControl(Cooler& cooler, bool on);
    void                                Load();
    void                                Save();
    bool                                PausesArmoury();    /* these two: with the mutex held */
    std::string                         AsusCheck();        /* "asking", "answered", "silent" or empty: nobody asked */

    Platform&                           platform;
    std::filesystem::path               folder;
    Registry                            registry;
    std::mutex                          mutex;
    std::vector<std::unique_ptr<Cooler>> coolers;
    std::map<std::string, std::string>  saved;      /* key -> settings JSON, kept for coolers unplugged for now */
    std::optional<Clock::time_point>    asus_check_since;
    bool                                asus_answered = false;
};

/*---------------------------------------------------------*\
| Pictures travel between the app and the service as base64 |
\*---------------------------------------------------------*/
std::optional<std::vector<uint8_t>> DecodeBase64(const std::string& text);
std::string                         EncodeBase64(const std::vector<uint8_t>& data);

}
