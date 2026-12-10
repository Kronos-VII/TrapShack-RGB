// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/registry.h"
#include "check.h"

using namespace aio;

TEST(registry_finds_a_registered_model)
{
    Registry registry;
    CHECK(registry.Add({"Model A", {0x1234, 0x0001}, Support::Verified, std::nullopt, std::nullopt, "FW", -1}));

    const DeviceModel* found = registry.Find({0x1234, 0x0001});
    CHECK(found != nullptr);
    CHECK(found->name == "Model A");
    CHECK(found->support == Support::Verified);
}

TEST(registry_returns_nothing_for_unknown_devices)
{
    Registry registry;
    registry.Add({"Model A", {0x1234, 0x0001}, Support::Verified, std::nullopt, std::nullopt, "FW", -1});

    CHECK(registry.Find({0x1234, 0x0002}) == nullptr);
    CHECK(registry.Find({0x9999, 0x0001}) == nullptr);
}

TEST(registry_rejects_duplicate_usb_ids)
{
    Registry registry;
    CHECK(registry.Add({"Model A", {0x1234, 0x0001}, Support::Verified, std::nullopt, std::nullopt, "FW", -1}));
    CHECK(!registry.Add({"Model B", {0x1234, 0x0001}, Support::Experimental, std::nullopt, std::nullopt, "FW", -1}));

    CHECK(registry.Find({0x1234, 0x0001})->name == "Model A");
}

TEST(registry_lists_each_vendor_once)
{
    Registry registry;
    CHECK(registry.Vendors().empty());

    registry.Add({"Model A", {0x1234, 0x0001}, Support::Verified, std::nullopt, std::nullopt, "FW", -1});
    registry.Add({"Model B", {0x1234, 0x0002}, Support::Verified, std::nullopt, std::nullopt, "FW", -1});
    registry.Add({"Model C", {0x0B05, 0x0003}, Support::Verified, std::nullopt, std::nullopt, "FW", -1});

    CHECK(registry.Vendors() == std::vector<uint16_t>({0x1234, 0x0B05}));
}
