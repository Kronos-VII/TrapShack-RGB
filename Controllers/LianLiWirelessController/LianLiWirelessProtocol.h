/*---------------------------------------------------------*\
| LianLiWirelessProtocol.h                                  |
|                                                           |
|   Constants and device layouts for Lian Li wireless       |
|   devices (UNI FAN SL / TL Wireless, Strimer Wireless)    |
|   driven through the TX + RX USB dongle pair.             |
|                                                           |
|   Protocol details adapted from the lian-li-linux project |
|   (MIT, github.com/sgtaziz/lian-li-linux).                |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace LianLiWireless
{
    /*-----------------------------------------------------*\
    | USB IDs (two dongle generations)                      |
    \*-----------------------------------------------------*/
    static const uint16_t TX_IDS[2][2]      = { { 0x0416, 0x8040 }, { 0x1A86, 0xE304 } };
    static const uint16_t RX_IDS[2][2]      = { { 0x0416, 0x8041 }, { 0x1A86, 0xE305 } };

    static const uint8_t  EP_OUT            = 0x01;
    static const uint8_t  EP_IN             = 0x81;

    /*-----------------------------------------------------*\
    | USB commands                                          |
    \*-----------------------------------------------------*/
    static const uint8_t  USB_CMD_SEND_RF   = 0x10;
    static const uint8_t  USB_CMD_GET_MAC   = 0x11;

    /*-----------------------------------------------------*\
    | RF commands                                           |
    \*-----------------------------------------------------*/
    static const uint8_t  RF_SELECT         = 0x12;
    static const uint8_t  RF_SET_RGB        = 0x20;
    static const uint8_t  RF_MB_LIGHT_SYNC  = 0x27;

    static const size_t   RF_DATA_SIZE      = 240;
    static const size_t   RF_CHUNK_SIZE     = 60;
    static const size_t   RF_CHUNKS         = RF_DATA_SIZE / RF_CHUNK_SIZE;
    static const size_t   USB_PACKET_SIZE   = 64;

    /*-----------------------------------------------------*\
    | RGB upload limits (from the vendor uploader)          |
    \*-----------------------------------------------------*/
    static const size_t   RGB_MAX_COMPRESSED    = 12288;
    static const size_t   RGB_CHUNK_BYTES       = 220;
    static const size_t   RGB_MAX_FRAMES        = 4096;
    static const size_t   RGB_MAX_LEDS          = 255;
    static const size_t   DEVICE_RECORD_SIZE    = 42;

    typedef std::array<uint8_t, 6> Mac;

    /*-----------------------------------------------------*\
    | Device families with their LED geometry               |
    \*-----------------------------------------------------*/
    enum Family
    {
        FAMILY_UNKNOWN,
        FAMILY_SL,          /* UNI FAN SL V3 Wireless (LCD)     */
        FAMILY_TL,          /* UNI FAN TL / TL V3 Wireless      */
        FAMILY_SL_INF,      /* UNI FAN SL-INF / SL-INF V3       */
        FAMILY_SL_V4,       /* UNI FAN SL V4 Wireless           */
        FAMILY_CL,          /* UNI FAN CL / CL V2 / RL120       */
        FAMILY_P28,         /* UNI FAN P28 V2 Wireless          */
        FAMILY_AIO,         /* HydroShift II (wireless mode)    */
        FAMILY_STRIMER,     /* Strimer Wireless cables          */
        FAMILY_CASE,        /* Lancool 217 / V150 / screen ring */
    };

    struct DeviceInfo
    {
        Mac                 mac             = {};
        Mac                 master_mac      = {};
        uint8_t             channel         = 0;
        uint8_t             rx_type         = 0;
        uint8_t             device_type     = 0;
        uint8_t             fan_count       = 0;
        bool                right_attach    = false;
        std::array<uint8_t, 4> fan_types    = {};
        uint8_t             cmd_seq         = 0;
        std::array<uint8_t, 4> effect_index = {};
        bool                mb_light_sync   = false;
        std::array<uint8_t, 4> current_pwm  = {};
        std::array<uint16_t, 4> fan_rpm     = {};   /* slot 3 is the pump on AIOs */

        Family              family          = FAMILY_UNKNOWN;
        std::string         name;
        unsigned int        leds_per_fan    = 0;    /* 0 for fixed layouts  */
        unsigned int        pump_leds       = 0;
        unsigned int        total_leds      = 0;
    };

    /*-----------------------------------------------------*\
    | Classification                                        |
    \*-----------------------------------------------------*/
    inline void ClassifyFanByte(uint8_t b, DeviceInfo& info)
    {
        if(b >= 20 && b <= 22)          { info.family = FAMILY_SL;     info.name = "Lian Li UNI FAN SL Wireless";      info.leds_per_fan = 40; }
        else if(b >= 23 && b <= 26)     { info.family = FAMILY_SL;     info.name = "Lian Li UNI FAN SL Wireless LCD";  info.leds_per_fan = 40; }
        else if(b == 27 || (b >= 32 && b <= 35))
                                        { info.family = FAMILY_TL;     info.name = "Lian Li UNI FAN TL Wireless LCD";  info.leds_per_fan = 26; }
        else if(b >= 28 && b <= 31)     { info.family = FAMILY_TL;     info.name = "Lian Li UNI FAN TL Wireless";      info.leds_per_fan = 26; }
        else if(b >= 36 && b <= 39)     { info.family = FAMILY_SL_INF; info.name = "Lian Li UNI FAN SL-INF Wireless";  info.leds_per_fan = 44; }
        else if(b >= 40 && b <= 42)     { info.family = FAMILY_CL;     info.name = "Lian Li UNI FAN CL Wireless";      info.leds_per_fan = 24; }
        else if(b >= 43 && b <= 50)     { info.family = FAMILY_SL_INF; info.name = "Lian Li UNI FAN SL-INF FLEX Wireless"; info.leds_per_fan = 44; }
        else if(b >= 51 && b <= 58)     { info.family = FAMILY_TL;     info.name = "Lian Li UNI FAN TL FLEX Wireless";   info.leds_per_fan = 26; }
        else if(b >= 59 && b <= 62)     { info.family = FAMILY_SL_V4;  info.name = "Lian Li UNI FAN SL FLEX Wireless";   info.leds_per_fan = 52; }
        else if(b == 63)                { info.family = FAMILY_P28;    info.name = "Lian Li UNI FAN P28 V2 Wireless";  info.leds_per_fan = 9;  }
        else if(b == 126 || b == 127)   { info.family = FAMILY_CL;     info.name = "Lian Li UNI FAN CL FLEX Wireless"; info.leds_per_fan = 24; }
        else                            { info.family = FAMILY_UNKNOWN; info.leds_per_fan = 0; }
    }

    /*-----------------------------------------------------*\
    | Parse one 42-byte GetDev record. Returns false for    |
    | invalid records and for master dongles.               |
    \*-----------------------------------------------------*/
    inline bool ParseDeviceRecord(const uint8_t* data, DeviceInfo& info)
    {
        if(data[41] != 0x1C || data[18] == 0xFF)
        {
            return false;
        }

        info = DeviceInfo();

        for(size_t i = 0; i < 6; i++)
        {
            info.mac[i]        = data[i];
            info.master_mac[i] = data[6 + i];
        }

        bool zero_mac = true;
        for(uint8_t b : info.mac)
        {
            if(b != 0)
            {
                zero_mac = false;
            }
        }
        if(zero_mac)
        {
            return false;
        }

        info.channel        = data[12];
        info.rx_type        = data[13];
        info.device_type    = data[18];

        uint8_t raw_fans    = data[19];
        info.right_attach   = raw_fans >= 10;
        info.fan_count      = (uint8_t)(std::min<int>)(info.right_attach ? raw_fans - 10 : raw_fans, 4);

        for(size_t i = 0; i < 4; i++)
        {
            info.fan_types[i]    = data[24 + i];
            info.effect_index[i] = data[20 + i];
        }

        info.mb_light_sync  = (data[28] & 0x40) != 0;

        for(size_t i = 0; i < 4; i++)
        {
            info.current_pwm[i] = data[36 + i];

            /*---------------------------------------------*\
            | [28-35] RPM, big-endian; the top nibble of    |
            | each pair carries status flags                |
            \*---------------------------------------------*/
            info.fan_rpm[i]     = (uint16_t)(((data[28 + i * 2] & 0x0F) << 8) | data[29 + i * 2]);
        }
        info.cmd_seq        = data[40];

        switch(info.device_type)
        {
            case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
                info.family     = FAMILY_STRIMER;
                info.name       = "Lian Li Strimer Wireless";
                switch(info.device_type)
                {
                    case 1:  info.total_leds = 116; break;
                    case 2:  info.total_leds = 132; break;
                    case 3:  info.total_leds = 174; break;
                    case 4:  info.total_leds = 88;  break;
                    default: info.total_leds = 0;   break;
                }
                break;

            case 10:
            case 11:
                info.family     = FAMILY_AIO;
                info.name       = (info.device_type == 10) ? "Lian Li HydroShift II LCD-C Wireless" : "Lian Li HydroShift II LCD-S Wireless";
                info.pump_leds  = 24;
                info.leds_per_fan = 24;
                info.total_leds = 24 + 24 * info.fan_count;
                break;

            case 65:
                info.family     = FAMILY_CASE;
                info.name       = "Lian Li Lancool 217 Wireless";
                info.total_leds = 96;
                break;

            case 66:
                info.family     = FAMILY_CASE;
                info.name       = "Lian Li Lancool V150 Wireless";
                info.total_leds = 88;
                break;

            default:
                for(uint8_t b : info.fan_types)
                {
                    if(b != 0)
                    {
                        ClassifyFanByte(b, info);
                        break;
                    }
                }
                info.total_leds = info.leds_per_fan * info.fan_count;
                break;
        }

        /*-------------------------------------------------*\
        | The 8.8" screen ring (88) needs its USB lighting  |
        | interface, so it is not driven wirelessly.        |
        \*-------------------------------------------------*/
        if(info.family == FAMILY_UNKNOWN || info.total_leds == 0 || info.total_leds > RGB_MAX_LEDS)
        {
            return false;
        }

        return true;
    }

    /*-----------------------------------------------------*\
    | Receiver (master) records: another TX dongle that the |
    | RX hears. Used to avoid stealing devices from a PC    |
    | that is switched on.                                  |
    \*-----------------------------------------------------*/
    inline bool ParseMasterRecord(const uint8_t* data, Mac& mac)
    {
        if(data[41] != 0x1C || data[18] != 0xFF)
        {
            return false;
        }

        for(size_t i = 0; i < 6; i++)
        {
            mac[i] = data[i];
        }
        return true;
    }

    static const uint8_t  RF_PWM_CMD        = 0x10;

    /*-----------------------------------------------------*\
    | Fan speed. One frame sets all four slots of a device. |
    | Values are PWM 0-255; 6 in every slot hands the fans  |
    | back to the motherboard (SL V3 only).                 |
    \*-----------------------------------------------------*/
    static const uint8_t  PWM_MB_SYNC       = 6;

    inline bool HasFans(const DeviceInfo& info)
    {
        /*-------------------------------------------------*\
        | The Lancool 217 and V150 cases carry fans too:    |
        | a front pair (slots 0-1) and a rear fan (slot 2)  |
        \*-------------------------------------------------*/
        if(info.family == FAMILY_CASE)
        {
            return(true);
        }

        return((info.family != FAMILY_STRIMER) && (info.family != FAMILY_UNKNOWN)
            && ((info.fan_count > 0) || (info.family == FAMILY_AIO)));
    }

    inline bool SupportsMbPwmSync(const DeviceInfo& info)
    {
        return(info.family == FAMILY_SL);
    }

    /*-----------------------------------------------------*\
    | Lowest duty each family spins reliably at (percent)   |
    \*-----------------------------------------------------*/
    inline unsigned int MinDutyPercent(const DeviceInfo& info)
    {
        if(info.family == FAMILY_CASE) return(11);
        if(info.family == FAMILY_AIO)  return(10);

        uint8_t first = info.fan_types[0];
        bool    lcd   = false;
        for(uint8_t t : info.fan_types)
        {
            if((t >= 23 && t <= 27) || (t >= 32 && t <= 35) || t == 43 || t == 44 || t == 47 || t == 48
            || t == 51 || t == 52 || t == 55 || t == 56)
            {
                lcd = true;
            }
        }

        if(first >= 20 && first <= 26) return(14);              /* SL V3                        */
        if(first >= 27 && first <= 35) return(lcd ? 10 : 11);   /* TL V2, 10 with any LCD fan   */
        if(first >= 36 && first <= 39) return(11);              /* SL-Infinity Wireless         */
        if(first >= 43 && first <= 50) return(10);              /* SL-INF FLEX                  */
        if(first >= 51 && first <= 58) return(11);              /* TL FLEX                      */
        if(first == 59 || first == 60) return(14);              /* SL FLEX 120 mm               */
        if(first == 63)                return(8);               /* P28 V2                       */
        return(10);                                             /* CL, CL FLEX, 140 mm SL FLEX  */
    }

    /*-----------------------------------------------------*\
    | Build the four slot values: fans, and the pump slot   |
    | (3) on AIOs. Unused slots stay 0.                     |
    \*-----------------------------------------------------*/
    inline std::array<uint8_t, 4> BuildPwm(const DeviceInfo& info, unsigned int fan_percent, unsigned int pump_percent)
    {
        std::array<uint8_t, 4> pwm = {};
        unsigned int           min = MinDutyPercent(info);

        auto duty = [min](unsigned int percent) -> uint8_t
        {
            percent = (std::max)(min, (std::min)(100u, percent));
            return((uint8_t)((percent * 255u + 50u) / 100u));
        };

        /*-------------------------------------------------*\
        | Cases: the front duty on slots 0 and 1, the rear  |
        | (passed as the second value) on slot 2, slot 3 0  |
        \*-------------------------------------------------*/
        if(info.family == FAMILY_CASE)
        {
            pwm[0] = duty(fan_percent);
            pwm[1] = duty(fan_percent);
            pwm[2] = duty(pump_percent);
            pwm[3] = 0;
            return(pwm);
        }

        for(unsigned int slot = 0; slot < 4; slot++)
        {
            bool pump_slot = (info.family == FAMILY_AIO) && (slot == 3);

            if(pump_slot)
            {
                pwm[slot] = duty(pump_percent);
            }
            else if(slot < info.fan_count)
            {
                pwm[slot] = duty(fan_percent);
            }

            /*---------------------------------------------*\
            | CL fans misbehave at 153-155                  |
            \*---------------------------------------------*/
            if(info.family == FAMILY_CL)
            {
                if(pwm[slot] == 153 || pwm[slot] == 154) pwm[slot] = 152;
                if(pwm[slot] == 155)                     pwm[slot] = 156;
            }
        }

        return(pwm);
    }
    static const uint8_t  RF_SAVE_CONFIG    = 0x15;
    static const uint8_t  RX_SLOT_LIMIT     = 14;
    static const size_t   MAX_BOUND_DEVICES = 10;
    static const size_t   MAX_BOUND_STRIMERS = 3;

    /*-----------------------------------------------------*\
    | Ring position (0..1) of every LED within its fan,     |
    | used so chasing effects travel around each ring.      |
    \*-----------------------------------------------------*/
    struct LedPosition
    {
        unsigned int    group;      /* fan / pump / strip index     */
        float           phase;      /* position around the ring     */
    };

    inline std::vector<LedPosition> BuildLedPositions(const DeviceInfo& info)
    {
        std::vector<LedPosition> pos;
        pos.reserve(info.total_leds);

        if(info.family == FAMILY_STRIMER || info.family == FAMILY_CASE)
        {
            for(unsigned int i = 0; i < info.total_leds; i++)
            {
                pos.push_back({ 0, (float)i / (float)info.total_leds });
            }
            return pos;
        }

        unsigned int group = 0;

        if(info.pump_leds > 0)
        {
            for(unsigned int i = 0; i < info.pump_leds; i++)
            {
                pos.push_back({ group, (float)i / (float)info.pump_leds });
            }
            group++;
        }

        for(unsigned int fan = 0; fan < info.fan_count; fan++, group++)
        {
            for(unsigned int i = 0; i < info.leds_per_fan; i++)
            {
                float phase;

                if(info.family == FAMILY_SL && info.leds_per_fan == 40)
                {
                    /*-------------------------------------*\
                    | SL: inner ring 0-11 + 20-31 (24),     |
                    | outer ring 12-19 + 32-39 (16)         |
                    \*-------------------------------------*/
                    if(i < 12)          phase = (float)i / 24.0f;
                    else if(i < 20)     phase = (float)(i - 12) / 16.0f;
                    else if(i < 32)     phase = (float)(i - 20 + 12) / 24.0f;
                    else                phase = (float)(i - 32 + 8) / 16.0f;
                }
                else if(info.family == FAMILY_TL && info.leds_per_fan == 26)
                {
                    /*-------------------------------------*\
                    | TL: two 13-LED ribbons (top/bottom)   |
                    \*-------------------------------------*/
                    phase = (float)(i % 13) / 13.0f;
                }
                else
                {
                    phase = (float)i / (float)info.leds_per_fan;
                }

                pos.push_back({ group, phase });
            }
        }

        return pos;
    }

    inline std::string MacToString(const Mac& mac)
    {
        static const char hex[] = "0123456789ABCDEF";
        std::string out;
        for(size_t i = 0; i < mac.size(); i++)
        {
            if(i > 0)
            {
                out += ':';
            }
            out += hex[mac[i] >> 4];
            out += hex[mac[i] & 0x0F];
        }
        return out;
    }
}
