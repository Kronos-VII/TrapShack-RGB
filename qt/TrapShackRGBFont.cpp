/*---------------------------------------------------------*\
| TrapShackRGBFont.cpp                                      |
|                                                           |
|   Functionality for TrapShack RGB custom font icons       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <QStringList>
#include <QFontDatabase>
#include "TrapShackRGBFont.h"

TrapShackRGBFont* TrapShackRGBFont::instance;

TrapShackRGBFont::TrapShackRGBFont()
{
}

TrapShackRGBFont *TrapShackRGBFont::Get()
{
    if(!instance)
    {
        instance = new TrapShackRGBFont();
        instance->fontId = QFontDatabase::addApplicationFont(":/fonts/TrapShackRGB.ttf");

        if(instance->fontId == -1)
        {
            printf("Cannot load requested font.\n");
        }
        else
        {
            QString family = QFontDatabase::applicationFontFamilies(instance->fontId).at(0);
            instance->font = QFont(family);
            instance->font.setStyleStrategy(QFont::PreferAntialias);
        }
    }

    return instance;
}

int TrapShackRGBFont::GetIconIDFromDeviceType(device_type type)
{
    /*-----------------------------------------------------*\
    | Return the icon int value for the given device        |
    | type value                                            |
    \*-----------------------------------------------------*/
    int icon;

    switch(type)
    {
    case DEVICE_TYPE_ACCESSORY:
        icon = TrapShackRGBFont::usb;
        break;
    case DEVICE_TYPE_MOTHERBOARD:
        icon = TrapShackRGBFont::mainboard;
        break;
    case DEVICE_TYPE_DRAM:
        icon = TrapShackRGBFont::dram;
        break;
    case DEVICE_TYPE_GPU:
        icon = TrapShackRGBFont::gpu;
        break;
    case DEVICE_TYPE_COOLER:
        icon = TrapShackRGBFont::cooler;
        break;
    case DEVICE_TYPE_LEDSTRIP:
        icon = TrapShackRGBFont::ledstrip;
        break;
    case DEVICE_TYPE_KEYBOARD:
        icon = TrapShackRGBFont::keyboard;
        break;
    case DEVICE_TYPE_MICROPHONE:
        icon = TrapShackRGBFont::mic;
        break;
    case DEVICE_TYPE_MOUSE:
        icon = TrapShackRGBFont::mouse;
        break;
    case DEVICE_TYPE_MOUSEMAT:
        icon = TrapShackRGBFont::mousemat;
        break;
    case DEVICE_TYPE_HEADSET:
        icon = TrapShackRGBFont::headset;
        break;
    case DEVICE_TYPE_HEADSET_STAND:
        icon = TrapShackRGBFont::headsetstand;
        break;
    case DEVICE_TYPE_GAMEPAD:
        icon = TrapShackRGBFont::gamepad;
        break;
    case DEVICE_TYPE_LIGHT:
        icon = TrapShackRGBFont::bulb;
        break;
    case DEVICE_TYPE_SPEAKER:
        icon = TrapShackRGBFont::music_speaker;
        break;
    case DEVICE_TYPE_VIRTUAL:
        icon = TrapShackRGBFont::virtual_controller;
        break;
    case DEVICE_TYPE_STORAGE:
        icon = TrapShackRGBFont::drive;
        break;
    case DEVICE_TYPE_CASE:
        icon = TrapShackRGBFont::pc_case;
        break;
    case DEVICE_TYPE_KEYPAD:
        icon = TrapShackRGBFont::keypad;
        break;
    case DEVICE_TYPE_LAPTOP:
        icon = TrapShackRGBFont::laptop;
        break;
    case DEVICE_TYPE_MONITOR:
        icon = TrapShackRGBFont::monitor;
        break;
    default:
        icon = TrapShackRGBFont::unknown;
        break;
    }

    return icon;
}

QString TrapShackRGBFont::icon(int glyph)
{
    return QChar(glyph);
}

QFont TrapShackRGBFont::GetFont()
{
    return Get()->font;
}

