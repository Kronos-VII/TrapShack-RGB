/*---------------------------------------------------------*\
| TrapShackLianLiCommandFans.h                              |
|                                                           |
|   Fans and pumps on Lian Li's 0416 command-packet devices |
|   (as L-Connect 3 2.1.29 drives them):                    |
|     UNI FAN TL hub            0416:7372  every fan alone  |
|     GALAHAD II Trinity        0416:7371 / 7373            |
|     GALAHAD II Vision         0416:7391 / 7395            |
|     HydroShift LCD            0416:7398 / 7399 / 739A     |
|                                                           |
|   Every command is a 64-byte packet: 01 <cmd> 00 00 00    |
|   <len> <payload>, written as an output report and        |
|   answered on interrupt-IN with the same header.          |
|     TL:     A1 handshake (3 bytes a fan), AA set fan,     |
|             B1 motherboard sync                            |
|     Coolers: 81 handshake (fan, pump rpm, coolant),       |
|             8B set fan, 8A set pump                       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <array>
#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include "TrapShackFanRegistry.h"

struct hid_device_;

namespace TrapShackLianLiCommand
{
    enum Kind
    {
        KIND_TL_HUB,        /* 7372                 */
        KIND_TRINITY,       /* 7371, 7373           */
        KIND_LCD_COOLER,    /* 7391, 7395, 7398-739A */
    };

    typedef std::array<unsigned char, 64> Packet;

    /*-----------------------------------------------------*\
    | Pure protocol helpers (tested without hardware)       |
    \*-----------------------------------------------------*/
    bool            KindFromPid(unsigned short pid, Kind& kind);
    Packet          Build(unsigned char command, const std::vector<unsigned char>& payload);
    bool            IsReply(const unsigned char* data, size_t size, unsigned char command);

    unsigned char   TlAddress(unsigned int port, unsigned int fan);
    Packet          TlSetFan(unsigned int port, unsigned int fan, unsigned int percent);
    Packet          TlSync(unsigned int port, unsigned int fan, bool motherboard);

    struct TlFan
    {
        unsigned int    port;
        unsigned int    fan;
        int             rpm;
    };
    std::vector<TlFan> TlDecodeHandshake(const unsigned char* data, size_t size);

    unsigned int    CoolerFanDuty(unsigned short pid, unsigned int percent);
    Packet          CoolerSetFan(unsigned short pid, unsigned int percent, bool motherboard);
    Packet          CoolerSetPump(unsigned int percent, bool motherboard);

    struct CoolerReading
    {
        int     fan_rpm     = -1;
        int     pump_rpm    = -1;
        float   coolant     = -1.0f;    /* < 0 when the cooler has none */
    };
    bool            CoolerDecodeHandshake(const unsigned char* data, size_t size, CoolerReading& out);

    /*-----------------------------------------------------*\
    | One device                                            |
    \*-----------------------------------------------------*/
    class Device : public TrapShackFanProvider
    {
    public:
        Device(hid_device_* dev, Kind kind, unsigned short pid, const std::string& key, const std::string& path, const std::string& name);
        ~Device();

        const std::string&                  Path() const { return(path); }

        std::vector<TrapShackFanChannel>    FanChannels() override;
        void                                SetFanPercent(const std::string& id, unsigned int percent) override;
        void                                ReleaseFan(const std::string& id) override;

    private:
        bool                                Send(const Packet& packet);
        bool                                Ask(unsigned char command, std::vector<unsigned char>& reply);
        void                                Poll();
        void                                Keepalive();

        std::mutex                          mutex;
        hid_device_*                        dev;
        Kind                                kind;
        unsigned short                      pid;
        std::string                         key;
        std::string                         path;
        std::string                         name;

        /* TL hub: one entry per fan address; coolers: "fans" and "pump" */
        struct Channel
        {
            std::string     id;
            std::string     label;
            bool            pump        = false;
            unsigned int    port        = 0;
            unsigned int    fan         = 0;
            int             rpm         = -1;
            int             wanted      = -1;
            bool            taken       = false;
            unsigned int    heard       = 0;    /* TL: polls in a row a fan was reported */
        };
        std::map<std::string, Channel>      channels;
        CoolerReading                       reading;
        bool                                silent_logged = false;
        std::chrono::steady_clock::time_point last_poll;
        std::chrono::steady_clock::time_point last_keepalive;
    };

    /*-----------------------------------------------------*\
    | Find devices (again): adds new ones, drops unplugged  |
    \*-----------------------------------------------------*/
    void            Rescan();
    void            CloseAll();
}
