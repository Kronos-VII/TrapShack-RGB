/*---------------------------------------------------------*\
| CorsairCommanderCoreController.h                          |
|                                                           |
|   Driver for Corsair Commander Core                       |
|                                                           |
|   Jeff P.                                                 |
|   Nikola Jurkovic (jurkovic.nikola)           14 Aug 2025 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <chrono>
#include <vector>
#include <hidapi.h>
#include "RGBController.h"
#include "DeviceGuardManager.h"
#include "TrapShackFanRegistry.h"
#include <mutex>

/*-----------------------------------------------------*\
| Packet size per device                                |
\*-----------------------------------------------------*/
#define CORSAIR_COMMANDER_CORE_PACKET_SIZE_V1       1025
#define CORSAIR_COMMANDER_CORE_PACKET_SIZE_V2       97
#define CORSAIR_COMMANDER_CORE_PACKET_SIZE_V3       65
#define CORSAIR_COMMANDER_CORE_XT_PACKET_SIZE       385

#define CORSAIR_COMMANDER_CORE_RGB_DATA_LENGTH      699
#define CORSAIR_COMMANDER_CORE_XT_RGB_DATA_LENGTH   1224

#define CORSAIR_QL_FAN_ZONE_OFFSET                  102
#define CORSAIR_COMMANDER_CORE_NUM_CHANNELS         6

#define CORSAIR_COMMANDER_CORE_PID                  0x0C1C
#define CORSAIR_COMMANDER_CORE2_PID                 0x0C32
#define CORSAIR_COMMANDER_CORE3_PID                 0x0C1D
#define CORSAIR_COMMANDER_CORE4_PID                 0x0C3C
#define CORSAIR_COMMANDER_CORE5_PID                 0x0C3D
#define CORSAIR_COMMANDER_CORE6_PID                 0x0C3E
#define CORSAIR_COMMANDER_CORE_XT_PID               0x0C2A

enum
{
    CORSAIR_COMMANDER_CORE_MODE_DIRECT          = 0x00,
};

class CorsairCommanderCoreController : public TrapShackFanProvider
{
public:
    CorsairCommanderCoreController(hid_device* dev_handle, const char* path, int pid, std::string dev_name);
    ~CorsairCommanderCoreController();

    std::string GetFirmwareString();
    std::vector<unsigned short int> GetLedCounts();
    std::string GetLocationString();
    std::string GetNameString();
    int GetPidInt();

    void        SetDirectColor
                (
                    std::vector<RGBColor>,
                    std::vector<zone>
                );

    void        KeepaliveThread();
    void        SetFanMode(bool external_rgb_port);

    /*-----------------------------------------------------*\
    | TrapShack Fan Control: speeds in software mode (the   |
    | mode this driver keeps the device in for lighting)    |
    \*-----------------------------------------------------*/
    std::vector<TrapShackFanChannel> FanChannels() override;
    void        SetFanPercent(const std::string& id, unsigned int percent) override;
    void        ReleaseFan(const std::string& id) override;
    void        SetLedAmount(int led_amount);

private:
    hid_device*                                         dev;
    std::thread*                                        keepalive_thread;
    std::atomic<bool>                                   keepalive_thread_run;
    std::atomic<bool>                                   controller_ready;
    std::string                                         location;
    std::vector<RGBColor>                               lastcolors;
    std::vector<zone>                                   lastzones;
    std::string                                         name;
    unsigned short int                                  version[3] = {0, 0, 0};
    int                                                 packet_size;
    int                                                 command_res_size;
    int                                                 pid;
    std::chrono::time_point<std::chrono::steady_clock>  last_commit_time;
    DeviceGuardManager*                                 guard_manager_ptr;

    /*-----------------------------------------------------*\
    | One endpoint open/read/write/close at a time, so fan  |
    | and lighting transactions never interleave            |
    \*-----------------------------------------------------*/
    std::recursive_mutex                                transaction_mutex;
    std::vector<TrapShackFanChannel>                    fan_cache;
    std::vector<bool>                                   fan_connected;
    std::chrono::time_point<std::chrono::steady_clock>  fan_cache_time;
    std::chrono::time_point<std::chrono::steady_clock>  fan_connected_time;
    int                                                 fan_wanted[7]   = { -1, -1, -1, -1, -1, -1, -1 };
    int                                                 fan_written[7]  = { -1, -1, -1, -1, -1, -1, -1 };
    std::chrono::time_point<std::chrono::steady_clock>  fan_last_write;

    bool        HasPump() const;
    int         FanChannelFromId(const std::string& id) const;
    void        WriteFanSpeeds(int extra_channel, int extra_percent);

    void        SendCommand(unsigned char command[2], unsigned char data[], unsigned short int data_len, unsigned char res[], bool dev_read = true);
    void        WriteData(unsigned char endpoint[2], unsigned char data_type[2], unsigned char data[], unsigned short int data_len);
    void        ReadData(unsigned char endpoint[2], unsigned char data[]);

    void        SendCommit();
    void        InitController();
};
