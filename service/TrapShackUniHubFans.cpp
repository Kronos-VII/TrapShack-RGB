/*---------------------------------------------------------*\
| TrapShackUniHubFans.cpp                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackUniHubFans.h"
#include "LogManager.h"

#include <hidapi.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <thread>

namespace TrapShackUniHub
{

static const unsigned short     LIAN_LI_VID     = 0x0CF2;
static const unsigned char      REPORT_ID       = 0xE0;

/*---------------------------------------------------------*\
| Protocol                                                  |
\*---------------------------------------------------------*/
bool ModelFromPid(unsigned short pid, Model& model)
{
    switch(pid)
    {
        case 0x7750:                        /* the first UNI HUB         */
        case 0xA106:                        /* SL, Redragon edition      */
        case 0xA100: model = MODEL_SL;      return(true);
        case 0xA101: model = MODEL_AL;      return(true);
        case 0xA102: model = MODEL_SL_INF;  return(true);
        case 0xA103:
        case 0xA104:
        case 0xA105: model = MODEL_V2;      return(true);
        default:                            return(false);
    }
}

unsigned char ModeCommand(Model model)
{
    switch(model)
    {
        case MODEL_SL:  return(0x31);
        case MODEL_AL:  return(0x42);
        default:        return(0x62);
    }
}

/*---------------------------------------------------------*\
| The duty byte, as L-Connect 3 sends it: the percent as-is |
| on SL / AL, and on SL-Infinity / V2 at least 10 with 0    |
| sent as 1 (the firmware decides whether that stops)       |
\*---------------------------------------------------------*/
unsigned char SpeedByte(Model model, unsigned int percent)
{
    unsigned int p = (std::min)(percent, 100u);

    switch(model)
    {
        case MODEL_SL_INF:
        case MODEL_V2:      return((unsigned char)((p == 0) ? 1 : (std::max)(10u, p)));
        default:            return((unsigned char)p);
    }
}

std::array<unsigned char, 4> ManualCommand(Model model, unsigned int channel)
{
    return(std::array<unsigned char, 4>{ REPORT_ID, 0x10, ModeCommand(model), (unsigned char)(0x10 << channel) });
}

std::array<unsigned char, 4> PwmSyncCommand(Model model, unsigned int channel)
{
    return(std::array<unsigned char, 4>{ REPORT_ID, 0x10, ModeCommand(model), (unsigned char)(0x11 << channel) });
}

std::array<unsigned char, 4> SpeedCommand(Model model, unsigned int channel, unsigned int percent)
{
    return(std::array<unsigned char, 4>{ REPORT_ID, (unsigned char)(0x20 + channel), 0x00, SpeedByte(model, percent) });
}

int RpmFromReport(Model model, const unsigned char* report, unsigned int channel)
{
    unsigned int offset = ((model == MODEL_V2) ? 2 : 1) + channel * 2;
    return((report[offset] << 8) | report[offset + 1]);
}

/*---------------------------------------------------------*\
| Hub                                                       |
\*---------------------------------------------------------*/
Hub::Hub(hid_device_* new_dev, Model new_model, const std::string& new_serial, const std::string& new_path, const std::string& new_name)
{
    dev     = new_dev;
    model   = new_model;
    serial  = new_serial;
    path    = new_path;
    name    = new_name;
}

Hub::~Hub()
{
    std::lock_guard<std::mutex> lock(mutex);

    /*-----------------------------------------------------*\
    | Hand every driven channel back to motherboard PWM     |
    \*-----------------------------------------------------*/
    for(unsigned int channel = 0; channel < 4; channel++)
    {
        if(manual[channel])
        {
            Send(PwmSyncCommand(model, channel));
        }
    }

    hid_close((hid_device*)dev);
}

bool Hub::Send(const std::array<unsigned char, 4>& command)
{
    unsigned char buffer[65];

    memset(buffer, 0, sizeof(buffer));
    memcpy(buffer, command.data(), command.size());

    /*-----------------------------------------------------*\
    | L-Connect sends fan commands as feature reports, and  |
    | the hubs read the two report types differently at the |
    | bottom of the range. Fall back to an output report on |
    | a hub that refuses features (older firmware)          |
    \*-----------------------------------------------------*/
    bool ok = false;

    if(!feature_refused)
    {
        ok = hid_send_feature_report((hid_device*)dev, buffer, sizeof(buffer)) > 0;
        if(!ok)
        {
            feature_refused = true;
            LOG_INFO("[TrapShack Fans] %s takes output reports for fan commands", name.c_str());
        }
    }

    if(!ok)
    {
        ok = hid_write((hid_device*)dev, buffer, sizeof(buffer)) > 0;
    }

    /*-----------------------------------------------------*\
    | The hub needs a moment between commands               |
    \*-----------------------------------------------------*/
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    return(ok);
}

int Hub::ChannelFromId(const std::string& id) const
{
    std::string prefix = "unihub:" + serial + ":";

    if(id.compare(0, prefix.size(), prefix) != 0)
    {
        return(-1);
    }

    int channel = atoi(id.c_str() + prefix.size());
    return((channel >= 0 && channel < 4) ? channel : -1);
}

std::vector<TrapShackFanChannel> Hub::FanChannels()
{
    std::lock_guard<std::mutex> lock(mutex);

    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    if(!cache.empty() && (now - cache_time) < std::chrono::milliseconds(900))
    {
        return(cache);
    }

    /*-----------------------------------------------------*\
    | Ask the hub to refresh its RPM report first: some     |
    | SL-Infinity revisions answer 0 or garbage without it  |
    \*-----------------------------------------------------*/
    Send(std::array<unsigned char, 4>{ REPORT_ID, 0x50, 0x00, 0x00 });

    unsigned char report[65];
    memset(report, 0, sizeof(report));
    report[0] = REPORT_ID;

    bool read = hid_get_input_report((hid_device*)dev, report, sizeof(report)) > 9;

    for(unsigned int channel = 0; channel < 4; channel++)
    {
        /*-------------------------------------------------*\
        | No UNI fan passes ~3000 rpm: a bigger number is a |
        | stale or half-read buffer (after hibernate the    |
        | SL-Infinity reports ~50000). Keep the last good   |
        \*-------------------------------------------------*/
        if(read)
        {
            int rpm = RpmFromReport(model, report, channel);
            if(rpm >= 0 && rpm <= 6000)
            {
                last_rpm[channel] = rpm;
                if(rpm > 0) present[channel] = true;
            }
        }
    }

    /*-----------------------------------------------------*\
    | Only channels with a fan on them. Until any channel   |
    | has spun (a few seconds after start, or every fan     |
    | stopped), all four are shown rather than none         |
    \*-----------------------------------------------------*/
    bool any = present[0] || present[1] || present[2] || present[3];

    cache.clear();

    for(unsigned int channel = 0; channel < 4; channel++)
    {
        if(any && !present[channel])
        {
            continue;
        }

        TrapShackFanChannel fan;

        fan.id          = "unihub:" + serial + ":" + std::to_string(channel);
        fan.name        = "Fan group " + std::to_string(channel + 1);
        fan.hardware    = name;
        fan.rpm         = last_rpm[channel];
        fan.percent     = wanted[channel];
        fan.min_percent = 0;

        cache.push_back(fan);
    }

    cache_time = now;
    return(cache);
}

void Hub::SetFanPercent(const std::string& id, unsigned int percent)
{
    std::lock_guard<std::mutex> lock(mutex);

    int channel = ChannelFromId(id);

    if(channel < 0)
    {
        return;
    }

    percent = (std::min)(percent, 100u);

    if(!manual[channel])
    {
        Send(ManualCommand(model, (unsigned int)channel));
        manual[channel] = true;
    }

    /*-----------------------------------------------------*\
    | The hub holds a speed: write on change only           |
    \*-----------------------------------------------------*/
    if(wanted[channel] != (int)percent)
    {
        Send(SpeedCommand(model, (unsigned int)channel, percent));
        wanted[channel] = (int)percent;
    }
}

void Hub::ReleaseFan(const std::string& id)
{
    std::lock_guard<std::mutex> lock(mutex);

    int channel = ChannelFromId(id);

    if(channel < 0 || !manual[channel])
    {
        return;
    }

    Send(PwmSyncCommand(model, (unsigned int)channel));
    manual[channel] = false;
    wanted[channel] = -1;
}

/*---------------------------------------------------------*\
| Hubs on this PC                                           |
\*---------------------------------------------------------*/
namespace
{
    std::mutex                          hubs_mutex;
    std::vector<std::unique_ptr<Hub>>   hubs;

    const char* ModelName(Model model, unsigned short pid)
    {
        switch(model)
        {
            case MODEL_SL:      return((pid == 0x7750) ? "Lian Li UNI HUB" : (pid == 0xA106) ? "Lian Li UNI HUB SL Redragon" : "Lian Li UNI HUB SL");
            case MODEL_AL:      return("Lian Li UNI HUB AL");
            case MODEL_SL_INF:  return("Lian Li UNI HUB SL-Infinity");
            default:            return((pid == 0xA104) ? "Lian Li UNI HUB AL V2" : "Lian Li UNI HUB SL V2");
        }
    }
}

void Rescan()
{
    std::lock_guard<std::mutex> lock(hubs_mutex);

    hid_device_info*         list    = hid_enumerate(LIAN_LI_VID, 0);
    std::vector<std::string> present;

    for(hid_device_info* info = list; info != nullptr; info = info->next)
    {
        Model model;

        /*-------------------------------------------------*\
        | The control interface (the one lighting uses)     |
        \*-------------------------------------------------*/
        if(!ModelFromPid(info->product_id, model) || (info->usage_page != 0xFF72 && info->interface_number != 1))
        {
            continue;
        }

        std::string path = info->path ? info->path : "";
        present.push_back(path);

        bool known = std::any_of(hubs.begin(), hubs.end(), [&](const std::unique_ptr<Hub>& hub) { return(hub->Path() == path); });

        if(known)
        {
            continue;
        }

        hid_device* dev = hid_open_path(info->path);

        if(dev == nullptr)
        {
            continue;
        }

        /*-------------------------------------------------*\
        | Serial when the hub has one, else its path        |
        \*-------------------------------------------------*/
        std::string serial;

        if(info->serial_number != nullptr)
        {
            for(const wchar_t* c = info->serial_number; *c; c++)
            {
                if(isalnum((int)(*c & 0x7F)))
                {
                    serial.push_back((char)*c);
                }
            }
        }

        if(serial.empty())
        {
            serial = std::to_string(std::hash<std::string>{}(path) % 1000000007ull);
        }

        Hub* hub = new Hub((hid_device_*)dev, model, serial, path, ModelName(model, info->product_id));
        hubs.emplace_back(hub);
        TrapShackFanRegistry::Register(hub);

        LOG_INFO("[TrapShack Fans] %s found", ModelName(model, info->product_id));
    }

    hid_free_enumeration(list);

    /*-----------------------------------------------------*\
    | Unplugged hubs                                        |
    \*-----------------------------------------------------*/
    for(std::vector<std::unique_ptr<Hub>>::iterator it = hubs.begin(); it != hubs.end();)
    {
        if(std::find(present.begin(), present.end(), (*it)->Path()) == present.end())
        {
            TrapShackFanRegistry::Unregister(it->get());
            it = hubs.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void CloseAll()
{
    std::lock_guard<std::mutex> lock(hubs_mutex);

    for(std::unique_ptr<Hub>& hub : hubs)
    {
        TrapShackFanRegistry::Unregister(hub.get());
    }

    hubs.clear();
}

}
