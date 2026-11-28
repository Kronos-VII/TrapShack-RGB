/*---------------------------------------------------------*\
| QMKTrapShackRGBControllerDetect.cpp                       |
|                                                           |
|   Detector for TrapShack RGB QMK Keyboard Protocol        |
|                                                           |
|   Kasper                                      10 Oct 2020 |
|   Jath03                                      28 May 2021 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <string>
#include <hidapi.h>
#include "DetectionManager.h"
#include "LogManager.h"
#include "QMKTrapShackRGBRev9Controller.h"
#include "QMKTrapShackRGBRevBController.h"
#include "QMKTrapShackRGBRevDController.h"
#include "ResourceManager.h"
#include "RGBController_QMKTrapShackRGBRev9.h"
#include "RGBController_QMKTrapShackRGBRevB.h"
#include "RGBController_QMKTrapShackRGBRevD.h"
#include "RGBController_QMKTrapShackRGBRevE.h"
#include "SettingsManager.h"

/*---------------------------------------------------------*\
| Protocol version                                          |
\*---------------------------------------------------------*/
#define QMK_TRAPSHACKRGB_PROTOCOL_VERSION_9          0x09
#define QMK_TRAPSHACKRGB_PROTOCOL_VERSION_B          0x0B
#define QMK_TRAPSHACKRGB_PROTOCOL_VERSION_C          0x0C
#define QMK_TRAPSHACKRGB_PROTOCOL_VERSION_D          0x0D
#define QMK_TRAPSHACKRGB_PROTOCOL_VERSION_E          0x0E

/*---------------------------------------------------------*\
| Usage and Usage Page                                      |
\*---------------------------------------------------------*/
#define QMK_USAGE_PAGE                          0xFF60
#define QMK_USAGE                               0x61

unsigned int GetProtocolVersion(hid_device *dev)
{
    unsigned char usb_buf[QMK_TRAPSHACKRGB_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, QMK_TRAPSHACKRGB_PACKET_SIZE);

    /*-----------------------------------------------------*\
    | Set up config table request packet                    |
    \*-----------------------------------------------------*/
    usb_buf[0x00] = 0x00;
    usb_buf[0x01] = QMK_TRAPSHACKRGB_GET_PROTOCOL_VERSION;

    int bytes_read = 0;
    do
    {
        hid_write(dev, usb_buf, QMK_TRAPSHACKRGB_PACKET_SIZE);
        bytes_read = hid_read_timeout(dev, usb_buf, QMK_TRAPSHACKRGB_PACKET_SIZE, QMK_TRAPSHACKRGB_HID_READ_TIMEOUT);
    } while(bytes_read <= 0);

    return usb_buf[1];
}

DetectedControllers DetectQMKTrapShackRGBControllers(hid_device_info *info, const std::string&)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    dev = hid_open_path(info->path);

    if(dev)
    {
        /*-------------------------------------------------*\
        | Use Rev9 controller for getting protocol version. |
        | Protocol version request may not change across    |
        | protocol versions                                 |
        \*-------------------------------------------------*/
        unsigned int version                                = GetProtocolVersion(dev);

        switch(version)
        {
            case QMK_TRAPSHACKRGB_PROTOCOL_VERSION_9:
                {
                QMKTrapShackRGBRev9Controller*     controller     = new QMKTrapShackRGBRev9Controller(dev, info->path);
                RGBController_QMKTrapShackRGBRev9* rgb_controller = new RGBController_QMKTrapShackRGBRev9(controller);

                detected_controllers.push_back(rgb_controller);
                }
                break;
            case QMK_TRAPSHACKRGB_PROTOCOL_VERSION_B:
                {
                QMKTrapShackRGBRevBController*     controller     = new QMKTrapShackRGBRevBController(dev, info->path);
                RGBController_QMKTrapShackRGBRevB* rgb_controller = new RGBController_QMKTrapShackRGBRevB(controller, false);

                detected_controllers.push_back(rgb_controller);
                }
                break;
            case QMK_TRAPSHACKRGB_PROTOCOL_VERSION_C:
                {
                QMKTrapShackRGBRevBController*     controller     = new QMKTrapShackRGBRevBController(dev, info->path);
                RGBController_QMKTrapShackRGBRevB* rgb_controller = new RGBController_QMKTrapShackRGBRevB(controller, true);

                detected_controllers.push_back(rgb_controller);
                }
                break;
            case QMK_TRAPSHACKRGB_PROTOCOL_VERSION_D:
                {
                QMKTrapShackRGBRevDController*     controller     = new QMKTrapShackRGBRevDController(dev, info->path);
                RGBController_QMKTrapShackRGBRevD* rgb_controller = new RGBController_QMKTrapShackRGBRevD(controller, true);

                detected_controllers.push_back(rgb_controller);
                }
                break;
            case QMK_TRAPSHACKRGB_PROTOCOL_VERSION_E:
                {
                QMKTrapShackRGBRevDController*     controller     = new QMKTrapShackRGBRevDController(dev, info->path);
                RGBController_QMKTrapShackRGBRevE* rgb_controller = new RGBController_QMKTrapShackRGBRevE(controller, true);

                detected_controllers.push_back(rgb_controller);
                }
                break;
            default:
                if (version == 0)
                {
                    LOG_WARNING("[QMK TrapShack RGB] Detection failed - the detected keyboard does not have the TrapShack RGB protocol feature enabled! \n"
                    "Please make sure your keyboard supports RGB Matrix, add OPENRGB_ENABLE = yes to the rules.mk inside your keymap folder, compile and flash again!");
                }
                else if (version < QMK_TRAPSHACKRGB_PROTOCOL_VERSION_9)
                {
                    LOG_WARNING("[QMK TrapShack RGB] Detection failed - the detected keyboard is using an outdated protocol version %i. Please update to to the update to the latest version of QMK-TrapShack RGB! \n"
                    "For officaly supported QMK boards grab <a href=\"https://github.com/Kasper24/QMK-OpenRGB\">url</a> \n"
                    "For Sonix boards grab <a href=\"https://github.com/SonixQMK/qmk_firmware/tree/sn32_openrgb\">url</a>", version);
                }
                else if (version > QMK_TRAPSHACKRGB_PROTOCOL_VERSION_E)
                {
                    LOG_WARNING("[QMK TrapShack RGB] Detection failed - the detected keyboard is using version protocol %i which is not supported by this TrapShack RGB build. Please update TrapShack RGB!", version);
                }
        }
    }

    return(detected_controllers);
}

void RegisterQMKDetectors()
{
    /*-----------------------------------------------------*\
    | Get QMKTrapShackRGB settings                          |
    \*-----------------------------------------------------*/
    json qmk_settings = ResourceManager::get()->GetSettingsManager()->GetSettings("QMKTrapShackRGBDevices");

    if(qmk_settings.contains("devices"))
    {
        for(unsigned int device_idx = 0; device_idx < qmk_settings["devices"].size(); device_idx++)
        {
            if( qmk_settings["devices"][device_idx].contains("usb_pid")
             && qmk_settings["devices"][device_idx].contains("usb_vid")
             && qmk_settings["devices"][device_idx].contains("name"))
            {
                std::string usb_pid_str = qmk_settings["devices"][device_idx]["usb_pid"];
                std::string usb_vid_str = qmk_settings["devices"][device_idx]["usb_vid"];
                std::string name        = qmk_settings["devices"][device_idx]["name"];

                /*-----------------------------------------*\
                | Parse hex string to integer               |
                \*-----------------------------------------*/
                unsigned short usb_pid  = std::stoi(usb_pid_str, 0, 16);
                unsigned short usb_vid  = std::stoi(usb_vid_str, 0, 16);

                REGISTER_DYNAMIC_HID_DETECTOR_IPU(name, DetectQMKTrapShackRGBControllers, usb_vid, usb_pid, 1, QMK_USAGE_PAGE, QMK_USAGE);
            }
        }
    }
}

REGISTER_DYNAMIC_DETECTOR("QMK TrapShack RGB Devices", RegisterQMKDetectors);
