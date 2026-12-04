/*---------------------------------------------------------*\
| TrapShackLianLiCommandFans.cpp                            |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackLianLiCommandFans.h"
#include "LogManager.h"

#include <hidapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <thread>

namespace TrapShackLianLiCommand
{

static const unsigned short NUVOTON_VID     = 0x0416;
static const unsigned char  REPORT_ID       = 0x01;

static const unsigned char  TL_HANDSHAKE    = 0xA1;
static const unsigned char  TL_SET_FAN      = 0xAA;
static const unsigned char  TL_SYNC         = 0xB1;

static const unsigned char  COOLER_HANDSHAKE = 0x81;
static const unsigned char  COOLER_SET_PUMP = 0x8A;
static const unsigned char  COOLER_SET_FAN  = 0x8B;

/* The coolers have no thermal failsafe of their own: speeds are re-sent */
static const std::chrono::seconds KEEPALIVE(15);

/*---------------------------------------------------------*\
| Protocol                                                  |
\*---------------------------------------------------------*/
bool KindFromPid(unsigned short pid, Kind& kind)
{
    switch(pid)
    {
        case 0x7372:                                    kind = KIND_TL_HUB;     return(true);
        case 0x7371: case 0x7373:                       kind = KIND_TRINITY;    return(true);
        case 0x7391: case 0x7395:
        case 0x7398: case 0x7399: case 0x739A:          kind = KIND_LCD_COOLER; return(true);
        default:                                                                return(false);
    }
}

Packet Build(unsigned char command, const std::vector<unsigned char>& payload)
{
    Packet packet;
    packet.fill(0);
    packet[0] = REPORT_ID;
    packet[1] = command;
    packet[5] = (unsigned char)(std::min)(payload.size(), (size_t)58);
    for(size_t i = 0; i < payload.size() && i < 58; i++)
    {
        packet[6 + i] = payload[i];
    }
    return(packet);
}

bool IsReply(const unsigned char* data, size_t size, unsigned char command)
{
    return(size >= 6 && data[0] == REPORT_ID && data[1] == command);
}

unsigned char TlAddress(unsigned int port, unsigned int fan)
{
    return((unsigned char)(((port & 0x0F) << 4) | (fan & 0x0F)));
}

/*---------------------------------------------------------*\
| TL: 0% is sent as 1 (stop), anything else 12-100          |
\*---------------------------------------------------------*/
Packet TlSetFan(unsigned int port, unsigned int fan, unsigned int percent)
{
    unsigned char pwm = (percent == 0) ? 1 : (unsigned char)(std::max)(12u, (std::min)(100u, percent));
    return(Build(TL_SET_FAN, { TlAddress(port, fan), pwm }));
}

Packet TlSync(unsigned int port, unsigned int fan, bool motherboard)
{
    return(Build(TL_SYNC, { (unsigned char)((motherboard ? 0x80 : 0x00) | TlAddress(port, fan)) }));
}

std::vector<TlFan> TlDecodeHandshake(const unsigned char* data, size_t size)
{
    std::vector<TlFan> fans;

    if(!IsReply(data, size, TL_HANDSHAKE))
    {
        return(fans);
    }

    size_t length  = (std::min)((size_t)data[5], (size_t)58);
    size_t records = length / 3;

    for(size_t i = 0; i < records && 6 + i * 3 + 2 < size; i++)
    {
        unsigned char header = data[6 + i * 3];

        if((header & 0x80) == 0)
        {
            continue;
        }

        TlFan fan;
        fan.port = (header >> 4) & 0x03;
        fan.fan  = header & 0x0F;
        fan.rpm  = (data[7 + i * 3] << 8) | data[8 + i * 3];

        std::vector<TlFan>::iterator same = std::find_if(fans.begin(), fans.end(), [&](const TlFan& f) { return(f.port == fan.port && f.fan == fan.fan); });
        if(same != fans.end()) *same = fan;
        else                   fans.push_back(fan);
    }

    return(fans);
}

/*---------------------------------------------------------*\
| Coolers: the percent 1:1, except the HydroShift LCD RGB   |
| (7399), which L-Connect maps 10-100 onto 12-95            |
\*---------------------------------------------------------*/
unsigned int CoolerFanDuty(unsigned short pid, unsigned int percent)
{
    percent = (std::min)(percent, 100u);

    if(pid != 0x7399)
    {
        return(percent);
    }

    double p = (double)(std::max)(10u, percent);
    return((unsigned int)std::lround(12.0 + (95.0 - 12.0) * (p - 10.0) / 90.0));
}

Packet CoolerSetFan(unsigned short pid, unsigned int percent, bool motherboard)
{
    return(Build(COOLER_SET_FAN, { (unsigned char)(motherboard ? 1 : 0), (unsigned char)CoolerFanDuty(pid, percent) }));
}

/*---------------------------------------------------------*\
| The pump never below 50 (about 2600 rpm): a margin above  |
| its real minimum                                          |
\*---------------------------------------------------------*/
Packet CoolerSetPump(unsigned int percent, bool motherboard)
{
    unsigned char duty = (unsigned char)(std::max)(50u, (std::min)(100u, percent));
    return(Build(COOLER_SET_PUMP, { (unsigned char)(motherboard ? 1 : 0), duty }));
}

bool CoolerDecodeHandshake(const unsigned char* data, size_t size, CoolerReading& out)
{
    if(!IsReply(data, size, COOLER_HANDSHAKE) || size < 10)
    {
        return(false);
    }

    out.fan_rpm  = (data[6] << 8) | data[7];
    out.pump_rpm = (data[8] << 8) | data[9];
    out.coolant  = -1.0f;

    if(data[5] >= 7 && size >= 13 && data[10] != 0)
    {
        out.coolant = (float)data[11] + (float)(data[12] % 10) / 10.0f;
    }

    /* No Lian Li fan or pump passes 6000 rpm: anything more is a stale read */
    if(out.fan_rpm > 6000 || out.pump_rpm > 6000)
    {
        return(false);
    }

    return(true);
}

/*---------------------------------------------------------*\
| Device                                                    |
\*---------------------------------------------------------*/
Device::Device(hid_device_* new_dev, Kind new_kind, unsigned short new_pid, const std::string& new_key, const std::string& new_path, const std::string& new_name)
{
    dev     = new_dev;
    kind    = new_kind;
    pid     = new_pid;
    key     = new_key;
    path    = new_path;
    name    = new_name;

    if(kind != KIND_TL_HUB)
    {
        Channel fans;
        fans.id     = "llcmd:" + key + ":fans";
        fans.label  = "Radiator fans";
        channels[fans.id] = fans;

        Channel pump;
        pump.id     = "llcmd:" + key + ":pump";
        pump.label  = "Pump";
        pump.pump   = true;
        channels[pump.id] = pump;
    }
}

Device::~Device()
{
    std::lock_guard<std::mutex> lock(mutex);

    /*-----------------------------------------------------*\
    | Hand everything back on the way out: TL fans to the   |
    | motherboard header, the cooler's pump to the CPU_FAN  |
    | header (or full speed) and its fans to a safe speed   |
    \*-----------------------------------------------------*/
    for(std::pair<const std::string, Channel>& entry : channels)
    {
        Channel& c = entry.second;
        if(!c.taken) continue;

        if(kind == KIND_TL_HUB)  Send(TlSync(c.port, c.fan, true));
        else if(c.pump)          Send(CoolerSetPump(100, true));
        else                     Send(CoolerSetFan(pid, 70, true));
    }

    hid_close((hid_device*)dev);
}

bool Device::Send(const Packet& packet)
{
    bool ok = hid_write((hid_device*)dev, packet.data(), packet.size()) > 0;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    return(ok);
}

/*---------------------------------------------------------*\
| Write a command and read until its answer (L-Connect's    |
| worst case is 450 ms; give up after 500)                  |
\*---------------------------------------------------------*/
bool Device::Ask(unsigned char command, std::vector<unsigned char>& reply)
{
    unsigned char buffer[1025];

    /* Drop anything queued, so only the answer to this request is read */
    while(hid_read_timeout((hid_device*)dev, buffer, sizeof(buffer), 0) > 0) {}

    if(!Send(Build(command, {})))
    {
        return(false);
    }

    std::chrono::steady_clock::time_point until = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);

    for(int tries = 0; tries < 32 && std::chrono::steady_clock::now() < until; tries++)
    {
        int read = hid_read_timeout((hid_device*)dev, buffer, sizeof(buffer), 100);

        if(read > 0 && IsReply(buffer, (size_t)read, command))
        {
            reply.assign(buffer, buffer + read);
            return(true);
        }
    }

    return(false);
}

void Device::Poll()
{
    std::vector<unsigned char> reply;
    unsigned char              command = (kind == KIND_TL_HUB) ? TL_HANDSHAKE : COOLER_HANDSHAKE;

    if(!Ask(command, reply))
    {
        if(!silent_logged)
        {
            LOG_WARNING("[TrapShack Fans] %s didn't answer; keeping the last readings", name.c_str());
            silent_logged = true;
        }
        return;
    }

    if(silent_logged)
    {
        LOG_INFO("[TrapShack Fans] %s is answering again", name.c_str());
        silent_logged = false;
    }

    if(kind == KIND_TL_HUB)
    {
        std::vector<TlFan> fans = TlDecodeHandshake(reply.data(), reply.size());

        for(std::pair<const std::string, Channel>& entry : channels)
        {
            entry.second.rpm = -1;
        }

        for(const TlFan& fan : fans)
        {
            std::string id = "llcmd:" + key + ":p" + std::to_string(fan.port) + "f" + std::to_string(fan.fan);
            Channel&    c  = channels[id];

            if(c.id.empty())
            {
                c.id    = id;
                c.port  = fan.port;
                c.fan   = fan.fan;
                c.label = "Port " + std::to_string(fan.port + 1) + " fan " + std::to_string(fan.fan + 1);
            }

            c.rpm   = (fan.rpm <= 6000) ? fan.rpm : c.rpm;
            c.heard = (std::min)(c.heard + 1, 100u);
        }

        /* A fan that stops being reported starts over (as L-Connect) */
        for(std::pair<const std::string, Channel>& entry : channels)
        {
            bool reported = std::any_of(fans.begin(), fans.end(), [&](const TlFan& f) { return(f.port == entry.second.port && f.fan == entry.second.fan); });
            if(!reported && !entry.second.taken) entry.second.heard = 0;
        }
    }
    else
    {
        CoolerReading now;

        if(CoolerDecodeHandshake(reply.data(), reply.size(), now))
        {
            reading = now;
            channels["llcmd:" + key + ":fans"].rpm = now.fan_rpm;
            channels["llcmd:" + key + ":pump"].rpm = now.pump_rpm;
        }
    }
}

void Device::Keepalive()
{
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    if((now - last_keepalive) < KEEPALIVE)
    {
        return;
    }
    last_keepalive = now;

    for(std::pair<const std::string, Channel>& entry : channels)
    {
        Channel& c = entry.second;
        if(!c.taken || c.wanted < 0) continue;

        if(kind == KIND_TL_HUB)  Send(TlSetFan(c.port, c.fan, (unsigned int)c.wanted));
        else if(c.pump)          Send(CoolerSetPump((unsigned int)c.wanted, false));
        else                     Send(CoolerSetFan(pid, (unsigned int)c.wanted, false));
    }
}

std::vector<TrapShackFanChannel> Device::FanChannels()
{
    std::lock_guard<std::mutex> lock(mutex);

    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    if((now - last_poll) >= std::chrono::milliseconds(900))
    {
        Poll();
        Keepalive();
        last_poll = now;
    }

    std::vector<TrapShackFanChannel> out;

    for(const std::pair<const std::string, Channel>& entry : channels)
    {
        const Channel& c = entry.second;

        /* A TL fan shows once it has been reported three polls in a row */
        if(kind == KIND_TL_HUB && c.heard < 3 && !c.taken)
        {
            continue;
        }

        TrapShackFanChannel fan;
        fan.id          = c.id;
        fan.name        = c.label;
        fan.hardware    = name;
        fan.rpm         = c.rpm;
        fan.percent     = c.wanted;
        fan.pump        = c.pump;
        fan.min_percent = c.pump ? 50 : ((kind == KIND_TL_HUB) ? 12 : 10);

        if(c.pump && reading.coolant >= 0.0f)
        {
            char text[32];
            snprintf(text, sizeof(text), "Pump (coolant %.1f C)", reading.coolant);
            fan.name = text;
        }

        out.push_back(fan);
    }

    return(out);
}

void Device::SetFanPercent(const std::string& id, unsigned int percent)
{
    std::lock_guard<std::mutex> lock(mutex);

    std::map<std::string, Channel>::iterator it = channels.find(id);

    if(it == channels.end())
    {
        return;
    }

    Channel& c = it->second;
    percent    = (std::min)(percent, 100u);

    /* Take a TL fan off the motherboard header first */
    if(kind == KIND_TL_HUB && !c.taken)
    {
        Send(TlSync(c.port, c.fan, false));
    }
    c.taken = true;

    if(c.wanted != (int)percent)
    {
        if(kind == KIND_TL_HUB)  Send(TlSetFan(c.port, c.fan, percent));
        else if(c.pump)          Send(CoolerSetPump(percent, false));
        else                     Send(CoolerSetFan(pid, percent, false));
        c.wanted = (int)percent;
    }
}

void Device::ReleaseFan(const std::string& id)
{
    std::lock_guard<std::mutex> lock(mutex);

    std::map<std::string, Channel>::iterator it = channels.find(id);

    if(it == channels.end() || !it->second.taken)
    {
        return;
    }

    Channel& c = it->second;

    if(kind == KIND_TL_HUB)  Send(TlSync(c.port, c.fan, true));
    else if(c.pump)          Send(CoolerSetPump(100, true));
    else                     Send(CoolerSetFan(pid, 70, true));

    c.taken  = false;
    c.wanted = -1;
}

/*---------------------------------------------------------*\
| Devices on this PC                                        |
\*---------------------------------------------------------*/
namespace
{
    std::mutex                              devices_mutex;
    std::vector<std::unique_ptr<Device>>    devices;

    const char* NameFor(unsigned short pid)
    {
        switch(pid)
        {
            case 0x7372: return("Lian Li UNI FAN TL hub");
            case 0x7371: return("Lian Li GALAHAD II Trinity Performance");
            case 0x7373: return("Lian Li GALAHAD II Trinity");
            case 0x7391:
            case 0x7395: return("Lian Li GALAHAD II Vision");
            case 0x7399: return("Lian Li HydroShift LCD RGB");
            case 0x739A: return("Lian Li HydroShift LCD TL");
            default:     return("Lian Li HydroShift LCD");
        }
    }
}

void Rescan()
{
    std::lock_guard<std::mutex> lock(devices_mutex);

    hid_device_info*         list = hid_enumerate(NUVOTON_VID, 0);
    std::vector<std::string> present;

    /*-----------------------------------------------------*\
    | The TL hub and the Trinity: their 0xFF1B command      |
    | interface. The LCD coolers have a single interface    |
    | (0xFF1A); take it whatever its page                   |
    \*-----------------------------------------------------*/
    for(hid_device_info* info = list; info != nullptr; info = info->next)
    {
        Kind kind;

        if(!KindFromPid(info->product_id, kind))
        {
            continue;
        }

        if(kind != KIND_LCD_COOLER && info->usage_page != 0xFF1B)
        {
            continue;
        }

        if(kind == KIND_LCD_COOLER && info->usage_page != 0xFF1A && info->usage_page < 0xFF00)
        {
            continue;
        }

        std::string path = info->path ? info->path : "";
        present.push_back(path);

        if(std::any_of(devices.begin(), devices.end(), [&](const std::unique_ptr<Device>& d) { return(d->Path() == path); }))
        {
            continue;
        }

        hid_device* dev = hid_open_path(info->path);

        if(dev == nullptr)
        {
            continue;
        }

        /*-------------------------------------------------*\
        | Lian Li units share one serial: key on the path   |
        \*-------------------------------------------------*/
        char id[16];
        snprintf(id, sizeof(id), "%04x%06llx", info->product_id, (unsigned long long)(std::hash<std::string>{}(path) % 0xFFFFFFull));

        Device* device = new Device((hid_device_*)dev, kind, info->product_id, id, path, NameFor(info->product_id));
        devices.emplace_back(device);
        TrapShackFanRegistry::Register(device);

        LOG_INFO("[TrapShack Fans] %s found", NameFor(info->product_id));
    }

    hid_free_enumeration(list);

    for(std::vector<std::unique_ptr<Device>>::iterator it = devices.begin(); it != devices.end();)
    {
        if(std::find(present.begin(), present.end(), (*it)->Path()) == present.end())
        {
            TrapShackFanRegistry::Unregister(it->get());
            it = devices.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void CloseAll()
{
    std::lock_guard<std::mutex> lock(devices_mutex);

    for(std::unique_ptr<Device>& device : devices)
    {
        TrapShackFanRegistry::Unregister(device.get());
    }

    devices.clear();
}

}
