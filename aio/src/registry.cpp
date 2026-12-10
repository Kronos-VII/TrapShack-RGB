// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/registry.h"

#include <algorithm>
#include <utility>

namespace aio
{

bool Registry::Add(DeviceModel model)
{
    if(Find(model.id) != nullptr)
    {
        return false;
    }

    models_.push_back(std::move(model));
    return true;
}

const DeviceModel* Registry::Find(UsbId id) const
{
    const auto found = std::find_if(models_.begin(), models_.end(), [&](const DeviceModel& m) { return m.id == id; });
    return found == models_.end() ? nullptr : &*found;
}

std::vector<uint16_t> Registry::Vendors() const
{
    std::vector<uint16_t> vendors;
    for(const DeviceModel& model : models_)
    {
        if(std::find(vendors.begin(), vendors.end(), model.id.vid) == vendors.end())
        {
            vendors.push_back(model.id.vid);
        }
    }
    return vendors;
}

} // namespace aio
