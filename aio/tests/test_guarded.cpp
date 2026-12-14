// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/guarded.h"
#include "check.h"

using namespace aio;

namespace
{

const Clock::time_point         kNow{};
const std::chrono::milliseconds kFrameTime{100};
const std::chrono::milliseconds kInterval{40};

class FakeScreen : public ScreenDriver
{
public:
    int     pushes   = 0;
    int     built_in = 0;
    int     off      = 0;
    uint8_t last_red = 0;

    Status PushFrame(const Frame& frame) override { pushes++; last_red = frame.rgba[0]; return Status::Ok; }
    Status ShowBuiltIn() override { built_in++; return Status::Ok; }
    Status SwitchOff() override { off++; return Status::Ok; }
    bool   StillShowing() override { return true; }
};

class FakeFlash : public FlashWriter
{
public:
    Status next   = Status::Ok;
    int    stores = 0;

    Status StoreToFlash(const std::vector<Frame>&, std::chrono::milliseconds) override { stores++; return next; }
};

class FakeCooling : public CoolingDriver
{
public:
    unsigned              pump_percent = 0;
    std::vector<unsigned> fan_percents;
    int                   writes       = 0;
    int                   reads        = 0;
    Status                answer       = Status::Ok;
    std::optional<float>  coolant;

    Status SetSpeeds(unsigned pump, const std::vector<unsigned>& fans) override
    {
        pump_percent = pump;
        fan_percents = fans;
        writes++;
        return answer;
    }

    std::optional<CoolingReading> Read() override
    {
        reads++;
        CoolingReading reading;
        reading.coolant_celsius = coolant;
        return reading;
    }
};

DeviceModel ScreenModel(Support support)
{
    ScreenSpec screen;
    screen.width              = 320;
    screen.height             = 240;
    screen.min_frame_interval = kInterval;
    return {"Test screen", {1, 1}, support, screen, std::nullopt, "FW", -1};
}

DeviceModel CoolingModel(Support support)
{
    return {"Test cooler", {1, 2}, support, std::nullopt, CoolingSpec{1, 2, 40, 25}, "FW", -1};
}

// A device that reported a trusted firmware
WritePolicy Policy(const DeviceModel& model)
{
    WritePolicy policy(model.support, model.firmware_prefix);
    policy.SetFirmware(std::string("FW-1.0"));
    return policy;
}

Frame Picture(uint8_t value = 255)
{
    Frame frame(64, 48);
    frame.rgba.assign(frame.rgba.size(), value);
    return frame;
}

} // namespace

TEST(screen_experimental_device_is_refused_until_opt_in)
{
    const DeviceModel model = ScreenModel(Support::Experimental);
    WritePolicy       policy = Policy(model);
    FakeScreen        driver;
    GuardedScreen     screen(model, driver, policy);

    CHECK(screen.Show(Picture(), Fit::Cover, kNow) == Status::Refused);
    CHECK(driver.pushes == 0);

    policy.SetExperimentalOptIn(true);
    CHECK(screen.Show(Picture(), Fit::Cover, kNow) == Status::Ok);
    CHECK(driver.pushes == 1);
}

TEST(screen_untrusted_firmware_is_refused_even_when_verified)
{
    const DeviceModel model = ScreenModel(Support::Verified);
    WritePolicy       policy(model.support, model.firmware_prefix);
    FakeScreen        driver;
    GuardedScreen     screen(model, driver, policy);

    CHECK(screen.Show(Picture(), Fit::Cover, kNow) == Status::Refused);
    CHECK(screen.ShowBuiltIn() == Status::Refused);
    CHECK(driver.pushes == 0 && driver.built_in == 0);
}

TEST(screen_invalid_image_never_reaches_the_driver)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    GuardedScreen     screen(model, driver, policy);

    CHECK(screen.Show(Frame(), Fit::Cover, kNow) == Status::Refused);
    CHECK(driver.pushes == 0);
    CHECK(!screen.Showing());
}

TEST(screen_frames_that_come_too_soon_are_dropped)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    GuardedScreen     screen(model, driver, policy);

    CHECK(screen.Show(Picture(), Fit::Cover, kNow) == Status::Ok);
    CHECK(screen.Show(Picture(), Fit::Cover, kNow + std::chrono::milliseconds(10)) == Status::Refused);
    CHECK(screen.Show(Picture(), Fit::Cover, kNow + kInterval) == Status::Ok);
    CHECK(driver.pushes == 2);
}

TEST(screen_a_dropped_frame_does_not_replace_the_one_shown)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    GuardedScreen     screen(model, driver, policy);

    CHECK(screen.Show(Picture(200), Fit::Cover, kNow) == Status::Ok);
    CHECK(screen.Show(Picture(50), Fit::Cover, kNow + std::chrono::milliseconds(10)) == Status::Refused);
    CHECK(screen.Repeat(kNow + kInterval) == Status::Ok);
    CHECK(driver.last_red == 200);
}

TEST(screen_repeat_sends_the_last_frame_again_at_the_same_pace)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    GuardedScreen     screen(model, driver, policy);

    CHECK(screen.Repeat(kNow) == Status::Refused);     // nothing shown yet
    CHECK(screen.Show(Picture(), Fit::Cover, kNow) == Status::Ok);
    CHECK(screen.Repeat(kNow + std::chrono::milliseconds(10)) == Status::Refused);
    CHECK(screen.Repeat(kNow + kInterval) == Status::Ok);
    CHECK(driver.pushes == 2);

    CHECK(screen.ShowBuiltIn() == Status::Ok);
    CHECK(!screen.Showing());
    CHECK(screen.Repeat(kNow + kInterval * 3) == Status::Refused);
}

TEST(screen_without_a_screen_spec_refuses_everything)
{
    const DeviceModel model{"No screen", {1, 3}, Support::Verified, std::nullopt, std::nullopt, "FW", -1};
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    GuardedScreen     screen(model, driver, policy);

    CHECK(screen.Show(Picture(), Fit::Cover, kNow) == Status::Refused);
    CHECK(screen.ShowBuiltIn() == Status::Refused);
    CHECK(driver.pushes == 0 && driver.built_in == 0);
}

TEST(store_is_refused_when_the_device_has_no_flash_support)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    GuardedScreen     screen(model, driver, policy);

    screen.Gate().Confirm(kNow);
    CHECK(screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow) == Status::Refused);
}

TEST(store_needs_a_fresh_confirmation)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    FakeFlash         flash;
    GuardedScreen     screen(model, driver, policy, &flash);

    CHECK(screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow) == Status::Refused);

    screen.Gate().Confirm(kNow);
    CHECK(screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow) == Status::Ok);
    CHECK(flash.stores == 1);

    CHECK(screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow) == Status::Refused);
    CHECK(flash.stores == 1);
}

TEST(store_does_not_use_up_the_confirmation_on_a_bad_image)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    FakeFlash         flash;
    GuardedScreen     screen(model, driver, policy, &flash);

    screen.Gate().Confirm(kNow);
    CHECK(screen.Store({Picture(), Frame()}, Fit::Cover, kFrameTime, kNow) == Status::Refused);
    CHECK(screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow) == Status::Ok);
}

TEST(store_failure_locks_flash_writes_until_unlocked)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    FakeFlash         flash;
    flash.next = Status::Failed;
    GuardedScreen screen(model, driver, policy, &flash);

    screen.Gate().Confirm(kNow);
    CHECK(screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow) == Status::Failed);

    screen.Gate().Confirm(kNow);
    CHECK(screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow) == Status::Refused);
    CHECK(flash.stores == 1);     // no automatic retry reached the device

    screen.Gate().Unlock();
    flash.next = Status::Ok;
    screen.Gate().Confirm(kNow);
    CHECK(screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow) == Status::Ok);
}

TEST(built_in_display_works_even_while_flash_is_locked)
{
    const DeviceModel model  = ScreenModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeScreen        driver;
    FakeFlash         flash;
    flash.next = Status::Failed;
    GuardedScreen screen(model, driver, policy, &flash);

    screen.Gate().Confirm(kNow);
    screen.Store({Picture()}, Fit::Cover, kFrameTime, kNow);
    CHECK(screen.Gate().Locked());

    CHECK(screen.ShowBuiltIn() == Status::Ok);
    CHECK(driver.built_in == 1);
}

TEST(pump_is_never_commanded_below_its_floor)
{
    const DeviceModel model  = CoolingModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeCooling       driver;
    GuardedCooling    cooling(model, driver, policy);

    CHECK(cooling.SetPump(10) == Status::Ok);
    CHECK(driver.pump_percent == 40);

    CHECK(cooling.SetPump(150) == Status::Ok);
    CHECK(driver.pump_percent == 100);
}

TEST(fan_channel_and_percent_are_bounded_and_floored)
{
    const DeviceModel model  = CoolingModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeCooling       driver;
    GuardedCooling    cooling(model, driver, policy);

    CHECK(cooling.SetFan(2, 50) == Status::Refused);
    CHECK(cooling.SetFan(1, 250) == Status::Ok);
    CHECK(driver.fan_percents[1] == 100);
    CHECK(cooling.SetFan(0, 5) == Status::Ok);
    CHECK(driver.fan_percents[0] == 25 && driver.fan_percents[1] == 100);
}

TEST(cooling_experimental_blocks_writes_until_opt_in)
{
    const DeviceModel model  = CoolingModel(Support::Experimental);
    WritePolicy       policy = Policy(model);
    FakeCooling       driver;
    GuardedCooling    cooling(model, driver, policy);

    CHECK(cooling.SetPump(60) == Status::Refused);
    CHECK(cooling.SetFan(0, 60) == Status::Refused);
    CHECK(driver.writes == 0);
    CHECK(cooling.Read().has_value());     // reading is always allowed

    policy.SetExperimentalOptIn(true);
    CHECK(cooling.SetPump(60) == Status::Ok);
}

TEST(cooling_reads_need_trusted_firmware)
{
    const DeviceModel model = CoolingModel(Support::Verified);
    const WritePolicy policy(model.support, model.firmware_prefix);
    FakeCooling       driver;
    GuardedCooling    cooling(model, driver, policy);

    CHECK(!cooling.Read().has_value());
    CHECK(driver.reads == 0);
}

TEST(hand_back_never_touches_a_cooler_the_program_did_not_drive)
{
    const DeviceModel model  = CoolingModel(Support::Experimental);
    const WritePolicy policy = Policy(model);
    FakeCooling       driver;
    GuardedCooling    cooling(model, driver, policy);

    CHECK(cooling.HandBackPump(30.0f) == Status::Refused);
    CHECK(cooling.HandBackFan(0, 30.0f) == Status::Refused);
    CHECK(driver.writes == 0);
}

TEST(hand_back_follows_the_coolant_and_skips_unchanged_levels)
{
    const DeviceModel model  = CoolingModel(Support::Experimental);
    WritePolicy       policy = Policy(model);
    policy.SetExperimentalOptIn(true);
    FakeCooling    driver;
    GuardedCooling cooling(model, driver, policy);

    CHECK(cooling.SetPump(70) == Status::Ok);
    CHECK(cooling.SetFan(1, 70) == Status::Ok);
    policy.SetExperimentalOptIn(false);     // switched off: handing back still works

    CHECK(cooling.HandBackPump(25.0f) == Status::Ok);
    CHECK(driver.pump_percent == 60);
    CHECK(cooling.HandBackFan(1, 25.0f) == Status::Ok);
    CHECK(driver.fan_percents[1] == 35);

    const int before = driver.writes;
    CHECK(cooling.HandBackPump(26.0f) == Status::Ok);   // same level: nothing sent
    CHECK(driver.writes == before);

    CHECK(cooling.HandBackPump(45.0f) == Status::Ok);
    CHECK(driver.pump_percent == 100);
    CHECK(cooling.HandBackPump(std::nullopt) == Status::Ok);   // no reading: full pump
    CHECK(driver.pump_percent == 100);
    CHECK(cooling.HandBackFan(1, std::nullopt) == Status::Ok);
    CHECK(driver.fan_percents[1] == 60);
}

TEST(cooling_a_channel_nobody_set_runs_at_its_hand_back_level)
{
    const DeviceModel model  = CoolingModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeCooling       driver;
    GuardedCooling    cooling(model, driver, policy);

    CHECK(cooling.SetFan(0, 50) == Status::Ok);
    CHECK(driver.pump_percent == 100 && driver.fan_percents[1] == 60);     // no reading yet: cooling first

    GuardedCooling warm(model, driver, policy);
    driver.coolant = 40.0f;
    warm.Read();
    CHECK(warm.SetFan(0, 50) == Status::Ok);
    CHECK(driver.pump_percent == 80 && driver.fan_percents[1] == 68);
}

TEST(hand_back_is_sent_again_until_the_cooler_takes_it)
{
    const DeviceModel model  = CoolingModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeCooling       driver;
    GuardedCooling    cooling(model, driver, policy);

    CHECK(cooling.SetPump(90) == Status::Ok);
    driver.answer = Status::Failed;
    CHECK(cooling.HandBackPump(25.0f) == Status::Failed);
    driver.answer = Status::Ok;
    CHECK(cooling.HandBackPump(25.0f) == Status::Ok);
    CHECK(driver.writes == 3 && driver.pump_percent == 60);

    cooling.Forget();       // connected again: it may have forgotten
    CHECK(cooling.HandBackPump(25.0f) == Status::Ok);
    CHECK(driver.writes == 4);
}

TEST(cooling_an_impossible_coolant_temperature_is_no_reading)
{
    const DeviceModel model  = CoolingModel(Support::Verified);
    const WritePolicy policy = Policy(model);
    FakeCooling       driver;
    GuardedCooling    cooling(model, driver, policy);

    for(float broken : {0.0f, 255.0f, 100.0f})
    {
        driver.coolant = broken;
        CHECK(!cooling.Read()->coolant_celsius.has_value());
    }

    driver.coolant = 35.0f;
    CHECK(cooling.Read()->coolant_celsius == 35.0f);
}
