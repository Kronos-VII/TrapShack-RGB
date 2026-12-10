// Table of the devices the program knows about, looked up by USB id.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <vector>

#include "aio/types.h"

namespace aio
{

class Registry
{
public:
    // False if a model with the same USB id is already registered.
    bool Add(DeviceModel model);

    const DeviceModel* Find(UsbId id) const;

private:
    std::vector<DeviceModel> models_;
};

} // namespace aio
