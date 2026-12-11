// Stands in for the app's profiles in the detection test: there are none.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

class RGBController;

class ProfileManager
{
public:
    void LoadControllerConfiguration(RGBController*) {}
    void LoadControllerActiveProfile(RGBController*) {}
    void SaveConfiguration() {}
};
