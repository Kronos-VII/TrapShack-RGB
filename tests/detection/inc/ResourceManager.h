// Stands in for the app's resource manager in the detection test.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ProfileManager.h"
#include "SettingsManager.h"
#include "filesystem.h"

// Comes from Qt in the app
#define QT_TRANSLATE_NOOP(context, text) text

class ResourceManager
{
public:
    static ResourceManager* get()
    {
        static ResourceManager manager;
        return &manager;
    }

    SettingsManager* GetSettingsManager()   { return &settings; }
    ProfileManager*  GetProfileManager()    { return &profiles; }
    bool             IsLocalClient()        { return false; }
    void             RescanDevices()        {}

private:
    SettingsManager settings;
    ProfileManager  profiles;
};
