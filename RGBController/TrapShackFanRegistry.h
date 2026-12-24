/*---------------------------------------------------------*\
| TrapShackFanRegistry.h                                    |
|                                                           |
|   Device drivers that own a fan controller (Corsair       |
|   Commander Core / Pro, ...) register here, and TrapShack |
|   Fan Control drives the fans through them. The driver    |
|   already holds the device and its lock, so lighting and  |
|   fan commands never collide.                             |
|                                                           |
|   A driver registers in its constructor and unregisters   |
|   in its destructor; calls are made with the registry     |
|   lock held, so a driver is never used after it is gone.  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <algorithm>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

struct TrapShackFanChannel
{
    std::string     id;             /* stable: "<driver>:<serial or location>:<channel>" */
    std::string     name;
    std::string     hardware;
    int             rpm         = -1;
    int             percent     = -1;
    unsigned int    min_percent = 20;
    bool            pump        = false;
    bool            vrm         = false;    /* the small fan in a cooler's block, over the VRMs */
    bool            own_switch  = false;    /* the user switched this device on itself, so it runs with fan control off too */
    std::optional<float> liquid_celsius;   /* an AIO's coolant, so fans can follow it */
};

class TrapShackFanProvider
{
public:
    virtual                                     ~TrapShackFanProvider() {}

    /*-----------------------------------------------------*\
    | Cheap: drivers cache readings (about once a second)   |
    \*-----------------------------------------------------*/
    virtual std::vector<TrapShackFanChannel>    FanChannels()                                           = 0;
    virtual void                                SetFanPercent(const std::string& id, unsigned int percent) = 0;

    /*-----------------------------------------------------*\
    | Give the fan back to the device's own control (or a   |
    | safe speed when the device has none)                  |
    \*-----------------------------------------------------*/
    virtual void                                ReleaseFan(const std::string& id)                       = 0;
};

class TrapShackFanRegistry
{
public:
    static void Register(TrapShackFanProvider* provider)
    {
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        Providers().push_back(provider);
    }

    static void Unregister(TrapShackFanProvider* provider)
    {
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        std::vector<TrapShackFanProvider*>& list = Providers();
        list.erase(std::remove(list.begin(), list.end(), provider), list.end());
    }

    /*-----------------------------------------------------*\
    | Run with the registry locked                          |
    \*-----------------------------------------------------*/
    static void ForEach(const std::function<void(TrapShackFanProvider*)>& fn)
    {
        std::lock_guard<std::recursive_mutex> lock(Mutex());

        for(TrapShackFanProvider* provider : Providers())
        {
            fn(provider);
        }
    }

private:
    static std::recursive_mutex& Mutex()
    {
        static std::recursive_mutex mutex;
        return(mutex);
    }

    static std::vector<TrapShackFanProvider*>& Providers()
    {
        static std::vector<TrapShackFanProvider*> providers;
        return(providers);
    }
};
