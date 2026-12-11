// SPDX-License-Identifier: GPL-2.0-or-later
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
    FakeBulk    bulk;
    Device      device{&hid, &bulk, [](std::chrono::milliseconds) {}};

    Rig() { AnswerEverything(hid); }
};

} // namespace

TEST(ryujin_commands_are_65_byte_reports_with_exact_bytes)
{
    CHECK(SetDuties(30, 40) == Padded({0xEC, 0x1A, 0x01, 30, 40}));
    CHECK(SwitchMode(kModeFramebuffer) == Padded({0xEC, 0x51, 0x20}));
    CHECK(Wake() == Padded({0xEC, 0x5C, 0x10}));
    CHECK(FlushFramebuffer() == Padded({0xEC, 0x7F, 0x03, 0x00, 0x84, 0x03}));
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

    const auto duties = DecodeDuties(Reply(kReplyDuty, {{4, 30}, {5, 40}}));
    CHECK(duties.has_value() && duties->pump_percent == 30 && duties->fan_percent == 40);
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
    FakeBulk bulk;
    Device   device(&hid, &bulk, [](std::chrono::milliseconds) {});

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

TEST(ryujin_first_frame_wakes_the_panel_enters_framebuffer_then_flushes)
{
    Rig rig;

    CHECK(rig.device.PushFrame(Panel()) == Status::Ok);

    CHECK(rig.hid.writes.size() == 3);
    CHECK(rig.hid.writes[0] == Wake());
    CHECK(rig.hid.writes[1] == SwitchMode(kModeFramebuffer));
    CHECK(rig.hid.writes[2] == FlushFramebuffer());
    CHECK(rig.bulk.writes.size() == 1);
    CHECK(rig.bulk.writes[0].size() == kFrameBytes);
}

TEST(ryujin_later_frames_skip_the_mode_switch_until_it_is_due_again)
{
    Rig rig;

    for(int i = 0; i < 13; i++)
    {
        CHECK(rig.device.PushFrame(Panel()) == Status::Ok);
    }

    CHECK(rig.hid.Count(0x51) == 2);    // at the start, then once more at frame 13
    CHECK(rig.hid.Count(0x5C) == 1);
    CHECK(rig.hid.Count(0x7F) == 13);
}

TEST(ryujin_without_the_bulk_interface_frames_are_refused)
{
    FakeHid hid;
    Device  device(&hid, nullptr, [](std::chrono::milliseconds) {});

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
    CHECK(rig.hid.writes[0] == Wake());
}

TEST(ryujin_built_in_display_is_one_mode_switch)
{
    Rig rig;

    CHECK(rig.device.ShowBuiltIn() == Status::Ok);
    CHECK(rig.hid.writes.size() == 1);
    CHECK(rig.hid.writes[0] == SwitchMode(kModeBuiltIn));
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
    CHECK(rig.bulk.writes.size() == 1);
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
