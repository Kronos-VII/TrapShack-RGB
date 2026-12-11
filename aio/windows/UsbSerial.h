/*---------------------------------------------------------*\
| UsbSerial.h                                               |
|                                                           |
|   The serial number a USB device had when it was plugged  |
|   in, as Windows remembers it. Asking the device itself   |
|   is not enough: a Ryujin III can start answering with    |
|   its name instead, and would be taken for another one.   |
|                                                           |
|   Part of the TrapShack RGB project                       |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>

namespace aio
{

/* For the HID interface at this path. Empty when it has no serial number */
std::wstring UsbSerial(const std::string& hid_path);

}
