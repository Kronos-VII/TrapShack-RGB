// SPDX-License-Identifier: GPL-2.0-or-later
#include <chrono>
#include <future>
#include <thread>

#include "aio/guarded.h"
#include "aio/ryujin3.h"
#include "check.h"
#include "fakes.h"

using namespace aio;
using namespace aio::ryujin3;
using namespace fakes;

namespace
{

const Clock::time_point kNow{};

Frame Panel()
{
    Frame frame(kLcdWidth, kLcdHeight);
    frame.rgba.assign(frame.rgba.size(), 255);
    return frame;
}

// A cooler that answers every request
struct Rig
{
    FakeHid     hid;
    FakeBulk    bulk{hid};
    Device      device{&hid, &bulk};

    Rig() { AnswerEverything(hid); }
};

} // namespace

TEST(ryujin_commands_are_65_byte_reports_with_exact_bytes)
{
    CHECK(SetDuties(30, 40) == Padded({0xEC, 0x1A, 0x01, 30, 40}));
    CHECK(ShowItem(kLive) == Padded({0xEC, 0x51, 0x20}));
    CHECK(ShowItem({0x10, 0x01, 0x05}) == Padded({0xEC, 0x51, 0x10, 0x01, 0x05}));
    CHECK(AnnounceFrame() == Padded({0xEC, 0x7F, 0x03, 0x00, 0x84, 0x03}));
    CHECK(Request(kRequestStatus) == Padded({0xEC, 0x99}));
}

TEST(ryujin_status_decodes_temperature_and_speeds)
{
    const auto status = DecodeStatus(Reply(kReplyStatus, {{5, 29}, {6, 3}, {7, 0xEC}, {8, 0x04}, {10, 0x66}, {11, 0x03}}));

    CHECK(status.has_value());
    CHECK(status->liquid_celsius > 29.29f && status->liquid_celsius < 29.31f);
    CHECK(status->pump_rpm == 1260);
    CHECK(status->fan_rpm == 870);
}

TEST(ryujin_replies_that_do_not_match_are_rejected)
{
    CHECK(!DecodeStatus(Reply(kReplyDuty, {})).has_value());
    CHECK(!DecodeStatus({0xEC, kReplyStatus}).has_value());

    std::vector<uint8_t> wrong_prefix = Reply(kReplyStatus, {});
    wrong_prefix[0] = 0xAA;
    CHECK(!DecodeStatus(wrong_prefix).has_value());

    const auto duties = DecodeDuties(Reply(kReplyDuty, {{3, 1}, {4, 30}, {5, 40}}));
    CHECK(duties.has_value() && duties->pump_percent == 30 && duties->fan_percent == 40);

    // The receipt for setting speeds has the same header, and no speeds in it
    CHECK(!DecodeDuties(Reply(kReplyDuty, {})).has_value());
}

TEST(ryujin_the_receipt_for_setting_speeds_is_never_read_as_zero_percent)
{
    Rig rig;
    rig.hid.late = Reply(kReplyDuty, {});

    const auto reading = rig.device.Read();
    CHECK(reading.has_value() && reading->pump_percent == 30u && reading->fan_percent == 40u);
}

TEST(ryujin_firmware_is_asked_for_and_decoded)
{
    CHECK(DecodeFirmware(FirmwareReply("AURJ2-S750-0108")).value() == "AURJ2-S750-0108");

    Rig rig;
    CHECK(rig.device.ReadFirmware().value() == "AURJ3-S5F9-0104");
    CHECK(rig.hid.writes.size() == 1 && rig.hid.writes[0] == Request(kRequestFirmware));
}

TEST(ryujin_a_silent_device_reports_no_firmware)
{
    FakeHid  hid;
    FakeBulk bulk(hid);
    Device   device(&hid, &bulk);

    CHECK(!device.ReadFirmware().has_value());
}

TEST(ryujin_speeds_are_one_command)
{
    Rig rig;

    CHECK(rig.device.SetSpeeds(90, {55}) == Status::Ok);
    CHECK(rig.hid.writes.size() == 1 && rig.hid.writes[0] == SetDuties(90, 55));
    CHECK(rig.device.SetSpeeds(90, {55, 55}) == Status::Refused);
}

TEST(ryujin_a_cooler_that_is_not_connected_takes_nothing)
{
    Rig rig;
    rig.device.Attach(nullptr, nullptr);

    CHECK(rig.device.SetSpeeds(90, {55}) == Status::Failed);
    CHECK(rig.device.PushFrame(Panel()) == Status::Refused);
    CHECK(!rig.device.ReadFirmware().has_value() && !rig.device.Read().has_value());
    CHECK(rig.hid.writes.empty());

    rig.device.Attach(&rig.hid, &rig.bulk);
    CHECK(rig.device.SetSpeeds(90, {55}) == Status::Ok);
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
}

TEST(ryujin_read_reports_pump_fan_and_coolant)
{
    Rig rig;

    const auto reading = rig.device.Read();
    CHECK(reading.has_value());
    CHECK(reading->pump_rpm == 1260);
    CHECK(reading->fan_rpm == 870);
    CHECK(reading->coolant_celsius.has_value());
    CHECK(reading->pump_percent == 30u && reading->fan_percent == 40u);
}

TEST(ryujin_read_still_reports_speeds_when_the_duty_reply_is_missing)
{
    Rig rig;
    rig.hid.replies.erase(kRequestDuty);

    const auto reading = rig.device.Read();
    CHECK(reading.has_value() && reading->pump_rpm == 1260);
    CHECK(!reading->pump_percent.has_value());
}

TEST(ryujin_a_picture_stays_up_for_as_long_as_frames_come)
{
    Rig rig;

    for(int i = 0; i < 100; i++)
    {
        CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    }

    CHECK(rig.hid.shown == 100);            // every one of them reached the glass
    CHECK(rig.hid.item[0] == 0x20);         // and the cooler never went back to its own animation
    CHECK(rig.hid.Count(0x51) == 1);        // switching again would blank the screen
    CHECK(rig.hid.Count(0x5C) == 0);
    CHECK(rig.bulk.writes.back().size() == kFrameBytes);
}

TEST(ryujin_a_frame_the_cooler_does_not_take_is_a_failure)
{
    Rig rig;
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);

    rig.hid.SwitchTo({0x14, 0, 0});
    CHECK(rig.device.PushFrame(Panel()) == Status::Failed);

    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);     // and the next one starts live mode again
    CHECK(rig.hid.shown == 2 && rig.hid.item[0] == 0x20);
}

TEST(ryujin_knows_when_another_program_took_its_screen)
{
    Rig rig;
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    CHECK(rig.device.StillShowing());

    rig.hid.SwitchTo({0x10, 0x01, 0x04});
    CHECK(!rig.device.StillShowing());

    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);     // taken back in one go
    CHECK(rig.hid.shown == 2);
}

TEST(ryujin_without_the_bulk_interface_frames_are_refused)
{
    FakeHid hid;
    Device  device(&hid, nullptr);

    CHECK(device.PushFrame(Panel()) == Status::Refused);
    CHECK(hid.writes.empty());
}

TEST(ryujin_a_frame_of_the_wrong_size_is_refused)
{
    Rig rig;

    CHECK(rig.device.PushFrame(Frame(100, 100)) == Status::Refused);
    CHECK(rig.hid.writes.empty() && rig.bulk.writes.empty());
}

TEST(ryujin_a_failed_frame_restarts_from_a_clean_mode_switch)
{
    Rig rig;
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);

    rig.bulk.works = false;
    CHECK(rig.device.PushFrame(Panel()) == Status::Failed);

    rig.bulk.works = true;
    rig.hid.writes.clear();
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    CHECK(rig.hid.item[0] == 0x20);
}

TEST(ryujin_a_screen_stuck_in_live_mode_is_brought_back)
{
    // Left that way by a program that ended in the middle of a frame
    Rig rig;
    rig.hid.item   = kLive;
    rig.hid.jammed = true;
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);

    // Or stuck while it runs
    rig.hid.jammed = true;
    CHECK(rig.device.PushFrame(Panel()) == Status::Failed);
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    CHECK(rig.hid.item[0] == 0x20);
}

TEST(ryujin_speeds_wait_for_the_frame_on_its_way)
{
    Rig rig;
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);

    std::future<Status> speeds;
    int                 during = -1;
    rig.bulk.during_write = [&]
    {
        speeds = std::async(std::launch::async, [&] { return rig.device.SetSpeeds(60, {40}); });
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        during = rig.hid.Count(0x1A);
    };
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);

    CHECK(during == 0);
    CHECK(speeds.get() == Status::Ok);
    CHECK(rig.hid.Count(0x1A) == 1 && rig.hid.writes.back() == SetDuties(60, 40));
}

TEST(ryujin_speeds_never_wait_long_for_a_stuck_screen)
{
    Rig rig;
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);

    rig.bulk.during_write = [&]
    {
        CHECK(std::async(std::launch::async, [&] { return rig.device.SetSpeeds(60, {40}); }).get() == Status::Ok);
        CHECK(rig.hid.Count(0x1A) == 1);
    };
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    CHECK(rig.hid.Count(0x1A) == 1);
}

TEST(ryujin_its_own_display_is_whatever_it_showed_before)
{
    Rig rig;
    rig.hid.item = {0x10, 0x01, 0x05};      // a GIF the user stored in the cooler

    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    CHECK(rig.device.ShowBuiltIn() == Status::Ok);
    CHECK(rig.hid.writes.back() == ShowItem({0x10, 0x01, 0x05}));
}

TEST(ryujin_its_own_display_is_the_rog_clip_when_nothing_else_is_known)
{
    Rig rig;
    CHECK(rig.device.ShowBuiltIn() == Status::Ok);
    CHECK(rig.hid.writes.size() == 1 && rig.hid.writes[0] == ShowItem(kRogClip));

    // Left in live mode by a program that ended badly: not something to go back to
    rig.hid.item = kLive;
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    CHECK(rig.device.ShowBuiltIn() == Status::Ok);
    CHECK(rig.hid.writes.back() == ShowItem(kRogClip));
}

TEST(ryujin_switched_off_it_still_knows_its_own_display)
{
    const std::vector<uint8_t> stored{0x10, 0x01, 0x05};
    {
        Rig rig;
        rig.device.ReadFirmware();
        rig.hid.item = {0x10, 0x01, 0x05};
        CHECK(rig.device.SwitchOff() == Status::Ok);
        CHECK(rig.hid.item[0] == 0x00 && rig.hid.writes.back() == Padded({0xEC, 0x51}));
        CHECK(rig.device.OwnDisplay() == stored);

        CHECK(rig.device.PushFrame(Panel()) == Status::Ok);     // and back on
        CHECK(rig.device.SwitchOff() == Status::Ok);
        CHECK(rig.device.OwnDisplay() == stored);
    }

    // After the PC was off: the program starts afresh, with a dark screen
    Rig rig;
    rig.hid.item = {0, 0, 0};
    rig.device.SetOwnDisplay(stored);
    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    CHECK(rig.device.ShowBuiltIn() == Status::Ok);
    CHECK(rig.hid.writes.back() == ShowItem({0x10, 0x01, 0x05}));

    // Never something that is not a display of its own
    for(const std::vector<uint8_t>& bad : {std::vector<uint8_t>{}, {0x10}, {0, 0, 0}, {0x20, 0, 0}, {1, 2, 3, 4}})
    {
        rig.device.SetOwnDisplay(bad);
        CHECK(rig.device.OwnDisplay() == stored);
    }
}

TEST(ryujin_standby_is_set_the_way_armoury_crate_does)
{
    // The 360 and its sisters. Standby brightness and display: bytes 12 and 13
    const std::vector<uint8_t> s750 = FakeHid::Display360();
    CHECK(DecodeStandby(s750, DisplayLayout::S750) == (Standby{0x64, 0x14}));
    CHECK(SetStandby(s750, DisplayLayout::S750, kStandbyOff) == Padded({0xEC, 0x5C, 0x01, 0x00, 0x64, 0x00, 0x00, 0x64, 0x14}));
    CHECK(SetStandby(s750, DisplayLayout::S750, {0x64, 0x14})
          == Padded({0xEC, 0x5C, 0x01, 0x00, 0x64, 0x00, 0x00, 0x64, 0x14, 0x00, 0x00, 0x00, 0x64, 0x14}));

    std::vector<uint8_t> off = s750;        // nothing up with the PC on either: byte 6 says so
    off[8] = 0x00;
    CHECK((*SetStandby(off, DisplayLayout::S750, kStandbyOff))[6] == 0x01);

    // The Extreme: bytes 15 and 16
    std::vector<uint8_t> s5f9 = Padded({0xEC, 0x5C, 0x00, 0x05, 0x01, 0x64, 0x01, 0x00, 0x00, 0x64, 0x10, 0x01, 0x02, 0x03, 0x04, 0x50, 0x14, 0x06, 0x07, 0x08, 0x09});
    CHECK(DecodeStandby(s5f9, DisplayLayout::S5F9) == (Standby{0x50, 0x14}));
    CHECK(SetStandby(s5f9, DisplayLayout::S5F9, kStandbyOff)
          == Padded({0xEC, 0x5C, 0x01, 0x05, 0x01, 0x64, 0x00, 0x00, 0x00, 0x64, 0x10, 0x01, 0x02, 0x03, 0x04, 0x00, 0x00, 0x06, 0x07, 0x08, 0x09}));

    // Armoury Crate leaves one with its backlight off alone
    std::vector<uint8_t> dark = s750;
    dark[7] = 0x00;
    CHECK(!SetStandby(dark, DisplayLayout::S750, kStandbyOff));
    s5f9[9] = 0x00;
    CHECK(!SetStandby(s5f9, DisplayLayout::S5F9, kStandbyOff));

    // An answer without any settings, or cut short
    CHECK(!DecodeDisplay(Padded({0xEC, 0x5C})));
    CHECK(!DecodeDisplay({0xEC, 0x5C, 0x00, 0x00, 0x64}));
    CHECK(DecodeDisplay(s750) == s750);

    CHECK(LayoutOf("AURJ2-S750-0108") == DisplayLayout::S750);
    CHECK(LayoutOf("AURJ3-S5F9-0104") == DisplayLayout::S5F9);
    CHECK(!LayoutOf("AURJ4-S999-0100"));
}

TEST(ryujin_stays_dark_with_the_pc_off)
{
    Rig rig;
    AnswerEverything(rig.hid, "AURJ2-S750-0108");
    rig.device.ReadFirmware();

    CHECK(rig.device.SwitchOff() == Status::Ok);
    CHECK(rig.hid.display[12] == 0x00 && rig.hid.display[13] == 0x00);
    CHECK(rig.hid.item[0] == 0x00);
    CHECK(rig.device.OwnStandby() == (std::vector<uint8_t>{0x64, 0x14}));

    // It keeps that: written once, and what it was is not forgotten
    CHECK(rig.device.SwitchOff() == Status::Ok);
    CHECK(rig.hid.Count(0x5C) == 1);
    CHECK(rig.device.OwnStandby() == (std::vector<uint8_t>{0x64, 0x14}));

    CHECK(rig.device.RestoreStandby() == Status::Ok);
    CHECK(rig.hid.display == FakeHid::Display360());
    CHECK(rig.device.OwnStandby().empty());
}

TEST(ryujin_says_so_when_it_will_not_stay_dark)
{
    Rig rig;
    AnswerEverything(rig.hid, "AURJ2-S750-0108");
    rig.device.ReadFirmware();
    rig.hid.keeps_display = false;
    CHECK(rig.device.SwitchOff() == Status::Failed);
    CHECK(rig.hid.item[0] == 0x00);             // dark for as long as the PC is on at least

    Rig unknown;                                // a layout nobody has seen: not touched
    AnswerEverything(unknown.hid, "AURJ4-S999-0100");
    unknown.device.ReadFirmware();
    CHECK(unknown.device.SwitchOff() == Status::Failed);
    CHECK(unknown.hid.Count(0x5C) == 0);
}

TEST(ryujin_all_four_models_are_registered_as_experimental)
{
    Registry registry;
    RegisterModels(registry);

    for(uint16_t pid : {0x1ADA, 0x1BCB, 0x1AA2, 0x1ADE})
    {
        const DeviceModel* model = registry.Find({kVendorId, pid});
        CHECK(model != nullptr);
        CHECK(model->support == Support::Experimental);
        CHECK(model->screen.has_value() && model->screen->width == 320 && model->screen->height == 240);
        CHECK(model->cooling.has_value() && model->cooling->pump_floor_percent == 20 && model->cooling->fan_floor_percent == 30);
        CHECK(model->firmware_prefix == "AURJ" && model->hid_interface == 1);
    }

    CHECK(registry.Find({kVendorId, 0x9999}) == nullptr);
}

TEST(ryujin_through_the_guard_firmware_floors_and_pacing_apply)
{
    Registry registry;
    RegisterModels(registry);
    const DeviceModel& model = *registry.Find({kVendorId, 0x1BCB});

    Rig            rig;
    WritePolicy    policy(model.support, model.firmware_prefix);
    GuardedCooling cooling(model, rig.device, policy);
    GuardedScreen  screen(model, rig.device, policy);

    policy.SetExperimentalOptIn(true);
    CHECK(cooling.SetPump(5) == Status::Refused);       // no firmware read yet
    CHECK(rig.hid.writes.empty());

    policy.SetFirmware(rig.device.ReadFirmware());
    CHECK(cooling.SetPump(5) == Status::Ok);
    CHECK(rig.hid.writes.back() == SetDuties(20, 60));  // lifted to the pump floor; the fan at its hand-back level
    CHECK(cooling.SetFan(0, 10) == Status::Ok);
    CHECK(rig.hid.writes.back() == SetDuties(20, 30));  // the fan's floor; the pump as it was set

    CHECK(screen.Show(Panel(), Fit::Cover, kNow) == Status::Ok);
    CHECK(screen.Show(Panel(), Fit::Cover, kNow + std::chrono::milliseconds(5)) == Status::Refused);
    CHECK(rig.hid.shown == 1);
}

TEST(ryujin_a_cooler_with_unknown_firmware_is_never_written)
{
    Registry registry;
    RegisterModels(registry);
    const DeviceModel& model = *registry.Find({kVendorId, 0x1ADA});

    Rig rig;
    rig.hid.replies[kRequestFirmware] = FirmwareReply("NOT-ASUS-1.0");
    WritePolicy    policy(model.support, model.firmware_prefix);
    GuardedCooling cooling(model, rig.device, policy);
    GuardedScreen  screen(model, rig.device, policy);
    policy.SetExperimentalOptIn(true);
    policy.SetFirmware(rig.device.ReadFirmware());
    rig.hid.writes.clear();

    CHECK(cooling.SetPump(50) == Status::Refused);
    CHECK(screen.Show(Panel(), Fit::Cover, kNow) == Status::Refused);
    CHECK(screen.ShowBuiltIn() == Status::Refused);
    CHECK(!cooling.Read().has_value());
    CHECK(rig.hid.writes.empty() && rig.bulk.writes.empty());
}
