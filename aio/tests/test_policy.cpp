// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/policy.h"
#include "check.h"

using namespace aio;

namespace
{
const Clock::time_point kStart{};
const auto              kSoon  = kStart + std::chrono::seconds(5);
const auto              kLater = kStart + FlashGate::kConfirmationWindow + std::chrono::seconds(1);

const CoolingSpec kSpec{1, 1, 20, 30};

WritePolicy Trusted(Support tier)
{
    WritePolicy policy(tier, "AURJ");
    policy.SetFirmware(std::string("AURJ3-S5F9-0104"));
    return policy;
}
} // namespace

TEST(policy_verified_devices_with_trusted_firmware_may_be_controlled)
{
    CHECK(Trusted(Support::Verified).MayControl());
}

TEST(policy_experimental_devices_need_opt_in)
{
    WritePolicy policy = Trusted(Support::Experimental);
    CHECK(!policy.MayControl());

    policy.SetExperimentalOptIn(true);
    CHECK(policy.MayControl());

    policy.SetExperimentalOptIn(false);
    CHECK(!policy.MayControl());
}

TEST(policy_nothing_is_written_before_a_trusted_firmware_is_seen)
{
    WritePolicy policy(Support::Verified, "AURJ");
    CHECK(!policy.MayControl());

    policy.SetFirmware(std::nullopt);
    CHECK(!policy.FirmwareTrusted());

    policy.SetFirmware(std::string("NOT-ASUS-1.0"));
    CHECK(!policy.MayControl());

    policy.SetFirmware(std::string("AURJ2-S750-0108"));
    CHECK(policy.MayControl());

    policy.SetFirmware(std::nullopt);   // a device that stops answering loses trust
    CHECK(!policy.MayControl());
}

TEST(policy_a_model_without_a_firmware_prefix_is_never_trusted)
{
    WritePolicy policy(Support::Verified, "");
    policy.SetFirmware(std::string("ANYTHING"));
    CHECK(!policy.MayControl());
}

TEST(hand_back_levels_are_quiet_when_cool_and_full_when_hot)
{
    const CoolingLevels cool = HandBackLevels(25.0f, kSpec);
    CHECK(cool.pump_percent == 60 && cool.fan_percent == 40);

    const CoolingLevels warm = HandBackLevels(35.0f, kSpec);
    CHECK(warm.pump_percent == 80 && warm.fan_percent == 70);

    const CoolingLevels hot = HandBackLevels(48.0f, kSpec);
    CHECK(hot.pump_percent == 100 && hot.fan_percent == 100);
}

TEST(hand_back_levels_without_a_reading_put_cooling_first)
{
    const CoolingLevels blind = HandBackLevels(std::nullopt, kSpec);
    CHECK(blind.pump_percent == 100 && blind.fan_percent == 60);
}

TEST(hand_back_levels_respect_the_floors)
{
    const CoolingLevels levels = HandBackLevels(20.0f, CoolingSpec{1, 1, 70, 50});
    CHECK(levels.pump_percent == 70 && levels.fan_percent == 50);
}

TEST(flash_gate_refuses_without_confirmation)
{
    FlashGate gate;
    CHECK(!gate.TryBegin(kSoon));
}

TEST(flash_gate_confirmation_works_once)
{
    FlashGate gate;
    gate.Confirm(kStart);

    CHECK(gate.TryBegin(kSoon));
    CHECK(!gate.TryBegin(kSoon));
}

TEST(flash_gate_confirmation_expires)
{
    FlashGate gate;
    gate.Confirm(kStart);

    CHECK(!gate.TryBegin(kLater));
}

TEST(flash_gate_locks_after_failure_until_unlocked)
{
    FlashGate gate;
    gate.Confirm(kStart);
    CHECK(gate.TryBegin(kSoon));

    gate.RecordFailure();
    CHECK(gate.Locked());

    gate.Confirm(kSoon);            // ignored while locked
    CHECK(!gate.TryBegin(kSoon));

    gate.Unlock();
    CHECK(!gate.Locked());
    gate.Confirm(kSoon);
    CHECK(gate.TryBegin(kSoon));
}
