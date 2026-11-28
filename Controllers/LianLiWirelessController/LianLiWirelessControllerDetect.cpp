/*---------------------------------------------------------*\
| LianLiWirelessControllerDetect.cpp                        |
|                                                           |
|   Detector for Lian Li wireless devices (TX + RX dongle)  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "DetectionManager.h"
#include "LianLiWirelessManager.h"

DetectedControllers DetectLianLiWirelessControllers()
{
    DetectedControllers detected;

    for(RGBController* controller : LianLiWireless::Manager::Detect())
    {
        detected.push_back(controller);
    }

    return(detected);
}

REGISTER_DETECTOR("Lian Li Wireless", DetectLianLiWirelessControllers);

REGISTER_CUSTOM_UDEV_RULE(lianli_wireless_tx,  "Lian Li Wireless TX",  "SUBSYSTEMS==\"usb\", ATTRS{idVendor}==\"0416\", ATTRS{idProduct}==\"8040\", TAG+=\"uaccess\"");
REGISTER_CUSTOM_UDEV_RULE(lianli_wireless_rx,  "Lian Li Wireless RX",  "SUBSYSTEMS==\"usb\", ATTRS{idVendor}==\"0416\", ATTRS{idProduct}==\"8041\", TAG+=\"uaccess\"");
REGISTER_CUSTOM_UDEV_RULE(lianli_wireless_tx2, "Lian Li Wireless TX2", "SUBSYSTEMS==\"usb\", ATTRS{idVendor}==\"1a86\", ATTRS{idProduct}==\"e304\", TAG+=\"uaccess\"");
REGISTER_CUSTOM_UDEV_RULE(lianli_wireless_rx2, "Lian Li Wireless RX2", "SUBSYSTEMS==\"usb\", ATTRS{idVendor}==\"1a86\", ATTRS{idProduct}==\"e305\", TAG+=\"uaccess\"");
