// Stands in for hidapi: the tests bring their own list of devices.
// SPDX-License-Identifier: GPL-2.0-or-later
#include <hidapi.h>

hid_device_info* hid_enumerate(unsigned short, unsigned short)  { return(nullptr); }
void             hid_free_enumeration(hid_device_info*)         { }
