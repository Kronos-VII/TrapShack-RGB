// The cooler hub inside the service, driven end to end with fake coolers.
// SPDX-License-Identifier: GPL-2.0-or-later
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <string>
#include <thread>

#include "aio/clip.h"
#include "TrapShackCoolerHub.h"
#include "check.h"
#include "fakes.h"
#include "nlohmann/json.hpp"

using namespace aio;
using namespace fakes;
using json = nlohmann::json;

namespace
{

const char* const kKey = "ryujin3-1bcb-test";

// The hub owns what it opens and lets go of it when it closes; the test keeps
// the fake cooler alive to look at it afterwards
class SharedHid : public HidChannel
{
public:
    explicit SharedHid(std::shared_ptr<FakeHid> fake) : real(std::move(fake)) {}

    bool                                Write(const std::vector<uint8_t>& report) override { return real->Write(report); }
    std::optional<std::vector<uint8_t>> Read(std::chrono::milliseconds timeout) override { return real->Read(timeout); }
    void                                Drain() override { real->Drain(); }

private:
    std::shared_ptr<FakeHid> real;
};

class SharedBulk : public BulkChannel
{
public:
    explicit SharedBulk(std::shared_ptr<FakeBulk> fake) : real(std::move(fake)) {}

    bool Write(const std::vector<uint8_t>& data, std::chrono::milliseconds timeout) override { return real->Write(data, timeout); }

    std::optional<std::vector<uint8_t>> Read(std::chrono::milliseconds timeout) override { return real->Read(timeout); }
    std::string                         Product() override { return real->Product(); }

private:
    std::shared_ptr<FakeBulk> real;
};

class FakePlatform : public Platform
{
public:
    std::vector<Candidate> present{{kKey, {kVendorId, 0x1BCB}, "path"}};
    bool                   with_bulk = true;
    std::string            firmware  = "AURJ3-S5F9-0104";
    Clock::time_point      now{};
    std::shared_ptr<FakeHid>  hid;              // the cooler most recently opened
    std::shared_ptr<FakeBulk> bulk;
    int                    opens = 0;
    bool                   openable = true;
    uint8_t                pump_duty = 30;      // what the cooler runs at when it is opened
    uint8_t                fan_duty  = 40;
    std::array<uint8_t, 3> item{0x14, 0, 0};    // and what its screen shows

    std::vector<Candidate> Scan(const Registry&) override { return present; }

    std::optional<Ports> Open(const Candidate&) override
    {
        opens++;
        if(!openable)
        {
            return std::nullopt;
        }
        Ports ports;
        hid = std::make_shared<FakeHid>();
        AnswerEverything(*hid, firmware);
        hid->RunAt(pump_duty, fan_duty);
        hid->item = item;
        ports.hid = std::make_unique<SharedHid>(hid);
        if(with_bulk)
        {
            bulk       = std::make_shared<FakeBulk>(*hid);
            ports.bulk = std::make_unique<SharedBulk>(bulk);
        }
        return ports;
    }

    std::vector<uint8_t> Jpeg(const Frame&, int) override { return {}; }
    void              Pause(std::chrono::milliseconds) override {}
    Clock::time_point Now() override { return now; }

    void Advance(std::chrono::milliseconds time) { now += time; }
};

// A fresh folder for each test's settings and pictures
struct Folder
{
    std::filesystem::path path;

    Folder()
    {
        static int count = 0;
        path = std::filesystem::temp_directory_path() / ("trapshack-hub-test-" + std::to_string(count++));
        std::filesystem::remove_all(path);
    }
    ~Folder() { std::filesystem::remove_all(path); }
};

json Ask(CoolerHub& hub, const json& request)
{
    return json::parse(hub.Handle(request.dump()));
}

json First(CoolerHub& hub)
{
    json list = Ask(hub, {{"cmd", "list"}});
    return list["coolers"].empty() ? json() : list["coolers"][0];
}

json Picture(uint16_t width = kLcdWidth, uint16_t height = kLcdHeight)
{
    std::vector<uint8_t> rgba(static_cast<size_t>(width) * height * 4, 200);
    for(size_t i = 3; i < rgba.size(); i += 4)
    {
        rgba[i] = 255;
    }
    return {{"cmd", "picture"}, {"key", kKey}, {"width", width}, {"height", height}, {"rgba", EncodeBase64(rgba)}};
}

// A hub that has found the cooler and read it once
struct Rig
{
    Folder       folder;
    FakePlatform platform;
    CoolerHub    hub{platform, folder.path};

    Rig()
    {
        hub.Rescan();
        hub.Tick();
    }

    void On()
    {
        Ask(hub, {{"cmd", "control"}, {"key", kKey}, {"on", true}});
        hub.Tick();
    }

    // Put a picture up
    json Show()
    {
        const json answer = Ask(hub, Picture());
        hub.Tick();
        return answer;
    }

    void Coolant(uint8_t whole)
    {
        platform.hid->replies[kRequestStatus] = Reply(kReplyStatus, {{5, whole}, {7, 0xEC}, {8, 0x04}, {10, 0x66}, {11, 0x03}});
    }

    void PumpStopped()
    {
        platform.hid->replies[kRequestStatus] = Reply(kReplyStatus, {{5, 30}, {7, 0}, {8, 0}, {10, 0x66}, {11, 0x03}});
    }

    void Second()
    {
        platform.Advance(std::chrono::seconds(1));
        hub.Tick();
    }
};

} // namespace

TEST(hub_finds_a_cooler_and_only_reads_it)
{
    Rig rig;

    const json cooler = First(rig.hub);
    CHECK(cooler["state"] == "ready");
    CHECK(cooler["firmware"] == "AURJ3-S5F9-0104");
    CHECK(cooler["support"] == "experimental");
    CHECK(cooler["control"] == false);
    CHECK(cooler["reading"]["pump_rpm"] == 1260);
    CHECK(cooler["reading"]["fan_percent"] == 40);
    CHECK(cooler["screen"]["available"] == true);

    CHECK(rig.platform.hid->Count(0x1A) == 0);
    CHECK(rig.platform.hid->Count(0x51) == 0);
    CHECK(rig.platform.bulk->writes.empty());
}

TEST(hub_offers_no_fans_until_control_is_switched_on)
{
    Rig rig;
    CHECK(rig.hub.FanChannels().empty());

    rig.On();
    const std::vector<TrapShackFanChannel> channels = rig.hub.FanChannels();
    CHECK(channels.size() == 2);
    CHECK(channels[0].id == std::string(kKey) + ":pump" && channels[0].pump && channels[0].min_percent == 20);
    CHECK(channels[0].rpm == 1260 && channels[0].percent == 30);
    CHECK(channels[1].id == std::string(kKey) + ":fan" && !channels[1].pump && channels[1].min_percent == 30);
    CHECK(channels[1].hardware == "ASUS ROG Ryujin III Extreme");
    CHECK(channels[1].vrm && !channels[0].vrm && channels[1].name == "VRM Fan");

    /* Its switch is the one on the Screens page, not the one for case fans */
    CHECK(channels[0].own_switch && channels[1].own_switch);

    /* Both carry the liquid temperature, so fans can follow it */
    const json reading = First(rig.hub)["reading"];
    CHECK(reading["coolant"].is_number() && channels[0].liquid_celsius && channels[1].liquid_celsius);
    CHECK(std::fabs(*channels[0].liquid_celsius - reading["coolant"].get<float>()) < 0.06f);
    CHECK(channels[1].liquid_celsius == channels[0].liquid_celsius);
}

TEST(hub_registers_with_fan_control)
{
    Rig  rig;
    rig.On();

    size_t seen = 0;
    TrapShackFanRegistry::ForEach([&](TrapShackFanProvider* provider) { seen += provider->FanChannels().size(); });
    CHECK(seen == 2);
}

TEST(hub_fan_control_drives_then_hands_back_following_the_coolant)
{
    Rig rig;
    rig.On();

    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 10);
    CHECK(rig.platform.hid->writes.back() == SetDuties(20, 35));   // the pump floor

    rig.hub.ReleaseFan(std::string(kKey) + ":pump");
    CHECK(rig.platform.hid->writes.back() == SetDuties(60, 35));   // 29.3 C: the quiet level

    rig.Coolant(45);
    rig.Second();
    CHECK(rig.platform.hid->writes.back() == SetDuties(100, 100)); // the loop got hot: everything to full

    const int before = rig.platform.hid->Count(0x1A);
    rig.Second();
    CHECK(rig.platform.hid->Count(0x1A) == before);                // same level: nothing sent
}

TEST(hub_never_hands_back_a_cooler_it_did_not_drive)
{
    Rig rig;
    rig.On();

    rig.hub.ReleaseFan(std::string(kKey) + ":pump");
    rig.hub.ReleaseFan(std::string(kKey) + ":fan");
    rig.Second();
    rig.hub.Close();
    CHECK(rig.platform.hid->Count(0x1A) == 0);
}

TEST(hub_ignores_fans_that_are_not_its_own)
{
    Rig rig;
    rig.On();

    rig.hub.SetFanPercent("lianli:0011223344:pump", 50);
    rig.hub.SetFanPercent(std::string(kKey) + ":fan7", 50);
    rig.hub.SetFanPercent("nothing", 50);
    CHECK(rig.platform.hid->Count(0x1A) == 0);
}

TEST(hub_switching_control_off_hands_back_and_restores_the_screen)
{
    Rig rig;
    rig.On();
    rig.hub.SetFanPercent(std::string(kKey) + ":fan", 80);
    CHECK(rig.Show()["ok"] == true);
    CHECK(rig.platform.hid->shown == 1);

    Ask(rig.hub, {{"cmd", "control"}, {"key", kKey}, {"on", false}});
    rig.hub.Tick();
    CHECK(rig.platform.hid->Count(0x1A) == 2);                     // driven, then handed back
    CHECK(rig.platform.hid->writes.back() == ShowItem(kRogClip));
    CHECK(rig.hub.FanChannels().empty());

    rig.Second();
    CHECK(rig.platform.hid->shown == 1);                           // the screen is left alone
}

TEST(hub_picture_is_sent_once_and_comes_back_after_a_restart)
{
    Rig rig;
    rig.On();
    CHECK(rig.Show()["ok"] == true);
    CHECK(rig.platform.hid->shown == 1);

    // The cooler keeps it up by itself
    for(int second = 0; second < 60; second++)
    {
        rig.Second();
    }
    CHECK(rig.platform.hid->shown == 1 && rig.platform.hid->item[0] == 0x20);
    CHECK(First(rig.hub)["screen_taken"] == false);

    // The service starts again: the same picture goes straight back up
    FakePlatform again;
    CoolerHub    hub(again, rig.folder.path);
    hub.Rescan();
    hub.Tick();
    CHECK(First(hub)["mode"] == "picture" && First(hub)["control"] == true);
    CHECK(again.hid->shown == 1);
    CHECK(again.bulk->writes[0][0] == 200);
}

TEST(hub_takes_its_screen_back_and_says_when_another_program_keeps_taking_it)
{
    Rig rig;
    rig.On();
    rig.Show();

    for(int time = 1; time <= 3; time++)
    {
        CHECK(First(rig.hub)["screen_taken"] == false);
        rig.platform.hid->SwitchTo({0x14, 0, 0});
        rig.Second();
        CHECK(rig.platform.hid->item[0] == 0x20 && rig.platform.hid->shown == 1 + time);
    }
    CHECK(First(rig.hub)["screen_taken"] == true);

    for(int second = 0; second < 62; second++)
    {
        rig.Second();
    }
    CHECK(First(rig.hub)["screen_taken"] == false);     // it stopped
}

TEST(hub_a_frame_that_does_not_make_it_is_sent_again_at_once)
{
    Rig rig;
    rig.On();
    rig.Show();

    rig.platform.bulk->works = false;
    rig.platform.Advance(std::chrono::milliseconds(100));
    Ask(rig.hub, Picture());
    rig.hub.Tick();
    CHECK(rig.platform.hid->shown == 1);

    rig.platform.bulk->works = true;
    rig.platform.Advance(std::chrono::milliseconds(500));
    rig.hub.Tick();
    CHECK(rig.platform.hid->shown == 2);
}

TEST(hub_pauses_armoury_crate_only_while_it_controls)
{
    Rig rig;
    CHECK(First(rig.hub)["pause_armoury"] == false);
    rig.hub.Handle(json{ { "cmd", "pause_armoury" }, { "key", kKey }, { "on", true } }.dump());
    CHECK(First(rig.hub)["pause_armoury"] == true);
    CHECK(!rig.hub.ArmouryPaused());        // not controlled yet

    rig.On();
    CHECK(rig.hub.ArmouryPaused());

    // Remembered when the service starts again
    FakePlatform again;
    CoolerHub    hub(again, rig.folder.path);
    CHECK(!hub.ArmouryPaused());
    hub.Rescan();
    CHECK(hub.ArmouryPaused());

    rig.hub.Handle(json{ { "cmd", "control" }, { "key", kKey }, { "on", false } }.dump());
    CHECK(!rig.hub.ArmouryPaused());
}

TEST(hub_lets_asus_check_for_updates_for_a_few_minutes)
{
    Rig        rig;
    const auto ask     = [&]() { return json::parse(rig.hub.Handle("{\"cmd\":\"asus_check\"}"))["ok"].get<bool>(); };
    const auto list    = [&]() { return json::parse(rig.hub.Handle("{\"cmd\":\"list\"}")); };
    const auto state   = [&]() { return list()["asus_check"].get<std::string>(); };
    const auto seconds = [&]() { return list()["asus_seconds"].get<int>(); };

    CHECK(!ask() && !rig.hub.AsusChecking());       // Armoury Crate isn't paused: it checks by itself
    rig.hub.AsusAnswered();                         // nobody asked
    CHECK(state().empty());

    rig.hub.Handle(json{ { "cmd", "pause_armoury" }, { "key", kKey }, { "on", true } }.dump());
    rig.On();
    CHECK(state().empty() && seconds() == 0);
    CHECK(ask() && rig.hub.AsusChecking() && state() == "asking");
    CHECK(rig.hub.ArmouryPaused());                 // the rest of it stays away meanwhile

    rig.platform.Advance(std::chrono::seconds(70));
    CHECK(ask() && seconds() == 70);                // asking twice doesn't start over

    rig.hub.AsusAnswered();
    CHECK(!rig.hub.AsusChecking() && state() == "answered" && seconds() == 0);

    CHECK(ask() && state() == "asking");
    rig.platform.Advance(std::chrono::minutes(4));
    CHECK(rig.hub.AsusChecking());
    rig.platform.Advance(std::chrono::minutes(2));
    CHECK(!rig.hub.AsusChecking() && state() == "silent");  // it never answered: not left running

    CHECK(ask());
    rig.hub.Handle(json{ { "cmd", "pause_armoury" }, { "key", kKey }, { "on", false } }.dump());
    CHECK(!rig.hub.AsusChecking() && state().empty());      // it asks by itself again
}

TEST(hub_leaves_armoury_crate_alone_when_it_does_not_know_the_firmware)
{
    Rig rig;
    rig.hub.Handle(json{ { "cmd", "pause_armoury" }, { "key", kKey }, { "on", true } }.dump());
    rig.On();
    CHECK(rig.hub.ArmouryPaused());

    // Updated meanwhile: TrapShack won't run it, so Armoury Crate has to
    FakePlatform updated;
    updated.firmware = "SOMETHING-ELSE";
    CoolerHub hub(updated, rig.folder.path);
    hub.Rescan();
    hub.Tick();
    CHECK(First(hub)["state"] == "unknown_firmware");
    CHECK(!hub.ArmouryPaused());
}

TEST(hub_refuses_pictures_that_do_not_fit_the_screen)
{
    Rig rig;
    rig.On();

    CHECK(Ask(rig.hub, Picture(100, 100))["ok"] == false);

    json broken = Picture();
    broken["rgba"] = "not base64!";
    CHECK(Ask(rig.hub, broken)["ok"] == false);
    CHECK(Ask(rig.hub, {{"cmd", "picture"}, {"key", "nobody"}})["ok"] == false);
    CHECK(rig.platform.bulk->writes.empty());
}

TEST(hub_a_picture_waits_for_control)
{
    Rig rig;

    CHECK(Ask(rig.hub, Picture())["ok"] == true);    // remembered
    rig.Second();
    CHECK(rig.platform.bulk->writes.empty());        // but not shown: control is off

    rig.On();
    CHECK(rig.platform.hid->shown == 1);
}

TEST(hub_a_cooler_that_stops_answering_gets_no_writes)
{
    Rig rig;
    rig.On();

    rig.platform.hid->replies.clear();
    for(int i = 0; i < 5; i++)
    {
        rig.Second();
    }
    CHECK(First(rig.hub)["state"] == "no_answer");

    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 70);
    CHECK(rig.platform.hid->Count(0x1A) == 0);
    CHECK(rig.hub.FanChannels().empty());

    for(int i = 0; i < 6; i++)
    {
        rig.Second();
    }
    CHECK(First(rig.hub)["state"] == "ready");
    CHECK(rig.hub.FanChannels().size() == 2);
}

TEST(hub_unknown_firmware_is_never_controlled)
{
    Folder       folder;
    FakePlatform platform;
    platform.firmware = "SOMETHING-ELSE";
    CoolerHub hub(platform, folder.path);
    hub.Rescan();
    hub.Tick();

    CHECK(First(hub)["state"] == "unknown_firmware");
    Ask(hub, {{"cmd", "control"}, {"key", kKey}, {"on", true}});
    Ask(hub, Picture());
    hub.SetFanPercent(std::string(kKey) + ":pump", 70);
    hub.Tick();

    CHECK(hub.FanChannels().empty());
    CHECK(platform.hid->Count(0x1A) == 0 && platform.hid->Count(0x51) == 0);
    CHECK(platform.bulk->writes.empty());
}

TEST(hub_live_faces_and_gifs_go_to_the_player)
{
    Rig rig;
    rig.On();
    CHECK(!rig.hub.PlayerWanted());
    CHECK(json::parse(rig.hub.PlayerScript({}))["screens"].empty());

    CHECK(Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "temps"}, {"accent", "#c8102e"}})["ok"] == true);
    const json script = json::parse(rig.hub.PlayerScript({50.0, std::nullopt}));
    CHECK(rig.hub.PlayerWanted());
    CHECK(script["cpu"] == 50.0 && script["gpu"].is_null());
    CHECK(script["screens"].size() == 1);
    CHECK(script["screens"][0]["kind"] == "face" && script["screens"][0]["width"] == 320);
    CHECK(script["screens"][0]["pump_rpm"] == 1260);

    Frame frame(kLcdWidth, kLcdHeight);
    rig.hub.PlayerFrame(kKey, frame);
    rig.hub.Tick();
    CHECK(rig.platform.hid->shown == 1);

    Ask(rig.hub, {{"cmd", "builtin"}, {"key", kKey}});
    rig.hub.Tick();
    CHECK(rig.platform.hid->writes.back() == ShowItem(kRogClip));
    CHECK(json::parse(rig.hub.PlayerScript({50.0, std::nullopt}))["screens"].empty());

    rig.hub.PlayerFrame(kKey, frame);                // a late frame is ignored
    rig.hub.Tick();
    CHECK(rig.platform.hid->shown == 1);
}

TEST(hub_keeps_a_layout_of_your_own)
{
    const json layout = {{"widgets", {{{"kind", "gpu_load"}, {"style", "number"}, {"x", 250}, {"y", 500}, {"size", 60}}}}};

    Rig rig;
    rig.On();
    CHECK(Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "custom"}, {"layout", layout}})["ok"] == true);

    Temperatures now;
    now.cpu_load = 23.0;
    now.gpu_load = 97.0;
    json script = json::parse(rig.hub.PlayerScript(now));
    CHECK(script["cpu_load"] == 23.0 && script["gpu_load"] == 97.0);
    CHECK(script["screens"][0]["face"] == "custom" && script["screens"][0]["layout"] == layout);
    CHECK(First(rig.hub)["layout"] == layout);

    // Another face and back: the layout is still there, also after a restart
    Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "clock"}});
    Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "custom"}});
    CHECK(First(rig.hub)["layout"] == layout);

    CoolerHub again(rig.platform, rig.folder.path);
    again.Rescan();
    CHECK(First(again)["layout"] == layout);

    // A bad one changes nothing
    CHECK(Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "custom"}, {"layout", {{"widgets", 3}}}})["ok"] == false);
    CHECK(First(rig.hub)["layout"] == layout);
}

TEST(hub_plays_a_picture_behind_a_layout)
{
    const auto behind = [](const std::string& bytes)
    {
        return json{{"cmd", "behind"}, {"key", kKey}, {"data", EncodeBase64(std::vector<uint8_t>(bytes.begin(), bytes.end()))}};
    };

    Rig rig;
    rig.On();
    Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "custom"}, {"layout", {{"widgets", json::array()}}}});
    CHECK(!json::parse(rig.hub.PlayerScript({}))["screens"][0].contains("behind"));

    CHECK(Ask(rig.hub, behind("MZ not a picture"))["ok"] == false);
    CHECK(Ask(rig.hub, behind(std::string("\x89PNG\r\n\x1a\n", 8) + "rest"))["ok"] == true);
    const json script = json::parse(rig.hub.PlayerScript({}))["screens"][0];
    CHECK(script.contains("behind") && std::filesystem::exists(std::filesystem::u8path(script.value("behind", ""))));
    CHECK(First(rig.hub)["behind"] == true);

    CHECK(Ask(rig.hub, {{"cmd", "behind"}, {"key", kKey}})["data"] == behind(std::string("\x89PNG\r\n\x1a\n", 8) + "rest")["data"]);

    Ask(rig.hub, behind("GIF89a and frames"));       // the player must not keep the older one
    CHECK(json::parse(rig.hub.PlayerScript({}))["screens"][0]["behind_version"] != script["behind_version"]);

    CHECK(Ask(rig.hub, behind(""))["ok"] == true);
    CHECK(First(rig.hub)["behind"] == false);
    CHECK(!json::parse(rig.hub.PlayerScript({}))["screens"][0].contains("behind"));
}

TEST(hub_keeps_what_a_screen_shows_for_a_profile)
{
    const std::string          first(32, 'a'), second(32, 'b'), third(32, 'c');
    const std::vector<uint8_t> gif   = {'G', 'I', 'F', '8', '9', 'a', 1, 2, 3};
    const std::vector<uint8_t> other = {'G', 'I', 'F', '8', '9', 'a', 4, 5, 6, 7};
    const auto keep   = [](const std::string& name) { return json{{"cmd", "keep"}, {"key", kKey}, {"name", name}}; };
    const auto recall = [](const std::string& name) { return json{{"cmd", "recall"}, {"key", kKey}, {"name", name}}; };

    Rig rig;
    rig.On();
    CHECK(Ask(rig.hub, keep(first))["ok"] == false);        // its own animation: nothing to keep

    // A GIF, then another one, and the first is back
    Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(gif)}});
    CHECK(Ask(rig.hub, keep(first))["ok"] == true);
    Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(other)}});
    const auto version = json::parse(rig.hub.PlayerScript({}))["screens"][0]["gif_version"];
    CHECK(Ask(rig.hub, recall(first))["ok"] == true);
    CHECK(First(rig.hub)["mode"] == "gif" && std::filesystem::file_size(rig.folder.path / (std::string(kKey) + ".gif")) == gif.size());
    CHECK(json::parse(rig.hub.PlayerScript({}))["screens"][0]["gif_version"] != version);

    // A picture
    rig.Show();
    CHECK(Ask(rig.hub, keep(second))["ok"] == true);
    Ask(rig.hub, {{"cmd", "builtin"}, {"key", kKey}});
    rig.Second();
    const auto shown = rig.platform.hid->shown;
    CHECK(Ask(rig.hub, recall(second))["ok"] == true);
    rig.Second();
    CHECK(First(rig.hub)["mode"] == "picture" && rig.platform.hid->shown == shown + 1 && rig.platform.bulk->writes.back()[0] == 200);

    // What is behind a layout comes back without changing what is chosen
    Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "custom"}, {"layout", {{"widgets", json::array()}}}});
    CHECK(Ask(rig.hub, keep(third))["ok"] == false);        // nothing behind it
    Ask(rig.hub, {{"cmd", "behind"}, {"key", kKey}, {"data", EncodeBase64(gif)}});
    CHECK(Ask(rig.hub, keep(third))["ok"] == true);
    Ask(rig.hub, {{"cmd", "behind"}, {"key", kKey}, {"data", ""}});
    CHECK(Ask(rig.hub, recall(third))["ok"] == true);
    CHECK(First(rig.hub)["mode"] == "face" && First(rig.hub)["behind"] == true);

    // Also after a restart, until its profile is gone; the cooler need not be there for that
    CoolerHub again(rig.platform, rig.folder.path);
    CHECK(Ask(again, {{"cmd", "drop"}, {"name", second}})["ok"] == true);
    again.Rescan();
    CHECK(Ask(again, recall(first))["ok"] == true);
    CHECK(Ask(again, recall(second))["ok"] == false);
    CHECK(First(again)["mode"] == "gif");
}

TEST(hub_a_new_colour_never_changes_what_is_chosen)
{
    const std::vector<uint8_t> gif = {'G', 'I', 'F', '8', '9', 'a', 1, 2, 3};

    Rig rig;
    rig.On();
    Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "temps"}, {"accent", "#c8102e"}});
    CHECK(Ask(rig.hub, {{"cmd", "accent"}, {"key", kKey}, {"accent", "#00ff00"}})["ok"] == true);
    CHECK(First(rig.hub)["accent"] == "#00ff00" && First(rig.hub)["face"] == "temps");
    CHECK(Ask(rig.hub, {{"cmd", "accent"}, {"key", kKey}, {"accent", "green"}})["ok"] == false);

    // The app asked while a face was up, and a GIF got there first
    Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(gif)}});
    CHECK(Ask(rig.hub, {{"cmd", "accent"}, {"key", kKey}, {"accent", "#0000ff"}})["ok"] == true);
    CHECK(First(rig.hub)["mode"] == "gif" && First(rig.hub)["accent"] == "#0000ff");
}

TEST(hub_keeps_only_under_names_it_gave_and_not_without_end)
{
    const std::vector<uint8_t> gif = {'G', 'I', 'F', '8', '9', 'a', 1, 2, 3};

    Rig rig;
    rig.On();
    Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(gif)}});

    for(const std::string& name : {std::string(), std::string("nul"), std::string("../") + std::string(29, 'a'), std::string(31, 'a'), std::string(33, 'a'), std::string(32, 'g')})
    {
        for(const char* cmd : {"keep", "recall", "drop"})
        {
            CHECK(Ask(rig.hub, {{"cmd", cmd}, {"key", kKey}, {"name", name}})["ok"] == false);
        }
    }
    CHECK(!std::filesystem::exists(rig.folder.path / "kept"));

    unsigned int kept = 0;
    for(unsigned int i = 0; i < 150; i++)
    {
        std::string name = std::to_string(i);
        name.insert(0, 32 - name.size(), '0');
        kept += Ask(rig.hub, {{"cmd", "keep"}, {"key", kKey}, {"name", name}})["ok"] == true;
    }
    CHECK(kept == 100);

    // A profile saved again: its copy is replaced under the same name, also with no room for more
    const auto        files = [&](){ return std::distance(std::filesystem::directory_iterator(rig.folder.path / "kept"), std::filesystem::directory_iterator()); };
    const std::string mine(32, '0');
    rig.Show();
    CHECK(Ask(rig.hub, {{"cmd", "keep"}, {"key", kKey}, {"name", mine}})["ok"] == true);
    CHECK(files() == 100);
    Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(gif)}});
    CHECK(Ask(rig.hub, {{"cmd", "recall"}, {"key", kKey}, {"name", mine}})["ok"] == true);
    CHECK(First(rig.hub)["mode"] == "picture");
    Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(gif)}});
    CHECK(Ask(rig.hub, {{"cmd", "keep"}, {"key", kKey}, {"name", mine}})["ok"] == true);
    rig.Show();
    CHECK(Ask(rig.hub, {{"cmd", "recall"}, {"key", kKey}, {"name", mine}})["ok"] == true);
    CHECK(First(rig.hub)["mode"] == "gif" && files() == 100);

    // One that can't be made leaves the copy there was
    std::filesystem::remove(rig.folder.path / (std::string(kKey) + ".gif"));
    CHECK(Ask(rig.hub, {{"cmd", "keep"}, {"key", kKey}, {"name", mine}})["ok"] == false);
    CHECK(Ask(rig.hub, {{"cmd", "recall"}, {"key", kKey}, {"name", mine}})["ok"] == true);
    CHECK(First(rig.hub)["mode"] == "gif");
}

TEST(hub_the_screen_can_be_turned_and_dimmed)
{
    Rig rig;
    rig.On();
    Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "temps"}, {"accent", "#c8102e"}});
    CHECK(First(rig.hub)["turn"] == 0 && First(rig.hub)["brightness"] == 100);

    CHECK(Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"turn", 90}})["ok"] == true);
    const json script = json::parse(rig.hub.PlayerScript({}));
    CHECK(script["screens"][0]["width"] == kLcdHeight && script["screens"][0]["height"] == kLcdWidth);

    // Its top left corner ends up at the top right of the panel
    Frame upright(kLcdHeight, kLcdWidth);
    for(size_t i = 3; i < upright.rgba.size(); i += 4) upright.rgba[i] = 255;
    upright.rgba[0] = 200;
    rig.hub.PlayerFrame(kKey, upright);
    rig.hub.Tick();
    const size_t corner = (kLcdWidth - 1) * 3 + 2;
    CHECK(rig.platform.hid->shown == 1 && rig.platform.bulk->writes.back()[corner] == 200);

    // Dimmer: the same frame again, without waiting for a new one
    CHECK(Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"brightness", 50}})["ok"] == true);
    rig.Second();
    CHECK(rig.platform.hid->shown == 2 && rig.platform.bulk->writes.back()[corner] == 100);

    CHECK(Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"turn", 45}})["ok"] == false);
    CHECK(Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"brightness", 5}})["ok"] == false);
    CHECK(First(rig.hub)["turn"] == 90 && First(rig.hub)["brightness"] == 50);

    FakePlatform again;
    CoolerHub    hub(again, rig.folder.path);
    hub.Rescan();
    CHECK(First(hub)["turn"] == 90 && First(hub)["brightness"] == 50);
}

TEST(hub_a_turned_screen_takes_upright_pictures)
{
    Rig rig;
    rig.On();
    CHECK(rig.Show()["ok"] == true);

    Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"turn", 270}});
    rig.Second();
    CHECK(rig.platform.hid->shown == 2);            // the one it had, fitted again
    CHECK(Ask(rig.hub, Picture())["ok"] == false);
    CHECK(Ask(rig.hub, Picture(kLcdHeight, kLcdWidth))["ok"] == true);
    rig.Second();
    CHECK(rig.platform.hid->shown == 3);
}

TEST(hub_faces_know_the_units_and_the_clock)
{
    Rig rig;
    rig.On();
    Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "clock"}, {"accent", "#c8102e"}});
    CHECK(First(rig.hub)["fahrenheit"] == false && First(rig.hub)["clock12"] == false);

    Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"fahrenheit", true}, {"clock12", true}});
    const json screen = json::parse(rig.hub.PlayerScript({}))["screens"][0];
    CHECK(screen["fahrenheit"] == true && screen["clock12"] == true);
}

TEST(hub_keeps_the_background_of_the_faces)
{
    Rig rig;
    rig.On();
    Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "cpu"}, {"accent", "#c8102e"}});
    CHECK(First(rig.hub)["back"] == "wave");

    CHECK(Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"back", "black"}})["ok"] == true);
    CHECK(First(rig.hub)["back"] == "black");
    CHECK(json::parse(rig.hub.PlayerScript({}))["screens"][0]["back"] == "black");
    CHECK(Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"back", "pink"}})["ok"] == false);
    CHECK(First(rig.hub)["back"] == "black");
}

TEST(hub_tells_what_is_on_the_screen)
{
    Rig rig;
    rig.On();
    CHECK(Ask(rig.hub, {{"cmd", "shown"}, {"key", kKey}})["ok"] == false);

    rig.Show();
    const json shown = Ask(rig.hub, {{"cmd", "shown"}, {"key", kKey}});
    CHECK(shown["width"] == kLcdWidth && shown["height"] == kLcdHeight);
    CHECK(shown["rgba"] == Picture()["rgba"]);
    const int frame = First(rig.hub)["frame"];

    Ask(rig.hub, {{"cmd", "builtin"}, {"key", kKey}});
    rig.hub.Tick();
    CHECK(Ask(rig.hub, {{"cmd", "shown"}, {"key", kKey}})["ok"] == false);
    CHECK(First(rig.hub)["frame"] == frame);
}

TEST(hub_faces_and_gifs_are_checked)
{
    Rig rig;
    rig.On();

    CHECK(Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "../../evil"}})["ok"] == false);
    CHECK(Ask(rig.hub, {{"cmd", "face"}, {"key", kKey}, {"face", "temps"}, {"accent", "red"}})["ok"] == false);

    const std::vector<uint8_t> gif = {'G', 'I', 'F', '8', '9', 'a', 1, 2, 3};
    CHECK(Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(gif)}, {"fit", "contain"}})["ok"] == true);
    CHECK(std::filesystem::file_size(rig.folder.path / (std::string(kKey) + ".gif")) == gif.size());
    CHECK(json::parse(rig.hub.PlayerScript({50.0, std::nullopt}))["screens"][0]["fit"] == "contain");

    const std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 1, 2, 3, 4, 5};
    CHECK(Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(png)}})["ok"] == false);

    std::vector<uint8_t> clip = NewClip();
    AddToClip(clip, png.data(), png.size(), std::chrono::milliseconds(40));
    CHECK(Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(clip)}})["ok"] == true);
    CHECK(Ask(rig.hub, {{"cmd", "behind"}, {"key", kKey}, {"data", EncodeBase64(clip)}})["ok"] == true);
    CHECK(Ask(rig.hub, {{"cmd", "behind"}, {"key", kKey}})["data"] == EncodeBase64(png));
    clip.pop_back();
    CHECK(Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(clip)}})["ok"] == false);
}

TEST(hub_closing_hands_back_with_a_margin_and_restores_the_screen)
{
    Rig rig;
    rig.On();
    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 50);
    rig.Show();
    rig.Coolant(38);
    rig.Second();

    rig.hub.Close();
    // 38 C plus the 5 C margin: 60 + 8 / 10 * 40 = 92 %, and the fan 35 + 8 / 10 * 65 = 87 %
    CHECK(rig.platform.hid->writes[rig.platform.hid->writes.size() - 2] == SetDuties(92, 87));
    CHECK(rig.platform.hid->writes.back() == ShowItem(kRogClip));
    CHECK(First(rig.hub).is_null());
}

TEST(hub_the_screen_goes_off_with_the_pc_and_comes_back)
{
    Folder folder;
    {
        FakePlatform platform;
        platform.item = {0x10, 0x01, 0x05};     // a GIF the user stored in the cooler
        CoolerHub hub(platform, folder.path);
        hub.Rescan();
        hub.Tick();
        Ask(hub, {{"cmd", "control"}, {"key", kKey}, {"on", true}});
        hub.Tick();
        hub.Close(true);
        CHECK(platform.hid->item[0] == 0x00);
    }

    // The PC starts again
    FakePlatform platform;
    platform.item = {0, 0, 0};
    CoolerHub hub(platform, folder.path);
    hub.Rescan();
    hub.Tick();
    CHECK(platform.hid->item == (std::array<uint8_t, 3>{0x10, 0x01, 0x05}));

    // Only once: from here on it is the user's again
    platform.hid->SwitchTo({0, 0, 0});
    hub.Tick();
    CHECK(platform.hid->item[0] == 0x00);
}

TEST(hub_the_screen_goes_off_for_sleep_and_comes_back)
{
    Rig rig;
    rig.On();
    rig.Show();
    rig.hub.Sleep();
    CHECK(rig.platform.hid->item[0] == 0x00);

    rig.Second();
    CHECK(rig.platform.hid->item[0] == 0x20 && rig.platform.hid->shown == 2);
}

TEST(hub_standby_is_the_coolers_again_once_the_user_wants_that)
{
    Folder               folder;
    std::vector<uint8_t> display;
    {
        FakePlatform platform;
        platform.firmware = "AURJ2-S750-0108";
        CoolerHub hub(platform, folder.path);
        hub.Rescan();
        hub.Tick();
        Ask(hub, {{"cmd", "control"}, {"key", kKey}, {"on", true}});
        hub.Tick();
        CHECK(hub.Close(true));
        display = platform.hid->display;
        CHECK(display[12] == 0x00 && display[13] == 0x00);
    }

    // After a restart of the PC
    FakePlatform platform;
    platform.firmware = "AURJ2-S750-0108";
    CoolerHub hub(platform, folder.path);
    hub.Rescan();
    platform.hid->display = display;
    hub.Tick();
    CHECK(platform.hid->display == display);

    Ask(hub, {{"cmd", "screen"}, {"key", kKey}, {"off_with_pc", false}});
    hub.Tick();
    CHECK(platform.hid->display == FakeHid::Display360());

    // The same when control is switched off
    Ask(hub, {{"cmd", "screen"}, {"key", kKey}, {"off_with_pc", true}});
    CHECK(hub.Sleep());
    CHECK(platform.hid->display[13] == 0x00);
    Ask(hub, {{"cmd", "control"}, {"key", kKey}, {"on", false}});
    hub.Tick();
    CHECK(platform.hid->display == FakeHid::Display360());
}

TEST(hub_the_screen_goes_off_when_the_cooler_misses_it_once)
{
    Rig rig;
    rig.On();
    rig.Show();
    rig.platform.hid->failing_writes = 1;
    CHECK(rig.hub.Sleep());
    CHECK(rig.platform.hid->item[0] == 0x00);

    rig.Second();
    rig.platform.hid->failing_writes = 1000;    // and says so when it never takes it
    CHECK(!rig.hub.Sleep());
}

TEST(hub_the_screen_stays_on_when_asked_to_or_not_ours)
{
    Rig rig;
    rig.hub.Sleep();                            // control is off: nothing is sent
    CHECK(rig.platform.hid->Count(0x51) == 0);

    rig.On();
    CHECK(First(rig.hub)["off_with_pc"] == true);
    CHECK(Ask(rig.hub, {{"cmd", "screen"}, {"key", kKey}, {"off_with_pc", false}})["ok"] == true);
    CHECK(First(rig.hub)["off_with_pc"] == false);
    rig.hub.Sleep();
    CHECK(rig.platform.hid->Count(0x51) == 0);

    rig.Show();
    rig.hub.Close(true);
    CHECK(rig.platform.hid->writes.back() == ShowItem(kRogClip));
}

TEST(hub_without_the_bulk_interface_still_runs_the_pump)
{
    Folder       folder;
    FakePlatform platform;
    platform.with_bulk = false;
    CoolerHub hub(platform, folder.path);
    hub.Rescan();
    hub.Tick();

    CHECK(First(hub)["screen"]["available"] == false);
    Ask(hub, {{"cmd", "control"}, {"key", kKey}, {"on", true}});
    hub.Tick();
    CHECK(hub.FanChannels().size() == 2);
}

TEST(hub_forgets_unplugged_coolers_and_finds_them_again)
{
    Rig rig;
    rig.platform.present.clear();
    rig.hub.Rescan();
    CHECK(First(rig.hub).is_null());

    rig.platform.present = {{kKey, {kVendorId, 0x1BCB}, "path"}};
    rig.hub.Rescan();
    rig.hub.Tick();
    CHECK(First(rig.hub)["state"] == "ready");
    CHECK(rig.platform.opens == 2);

    rig.hub.Rescan();                                // already open: not opened twice
    CHECK(rig.platform.opens == 2);
}

TEST(hub_a_cooler_that_went_deaf_is_opened_again)
{
    Rig rig;
    rig.On();
    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 50);
    rig.hub.ReleaseFan(std::string(kKey) + ":pump");

    // Sleep or a quick replug: the handle is dead, and at first it will not open either
    rig.platform.hid->replies.clear();
    rig.platform.openable = false;
    for(int i = 0; i < 12; i++)
    {
        rig.Second();
    }
    CHECK(First(rig.hub)["state"] == "no_answer");

    rig.platform.openable = true;
    for(int i = 0; i < 6; i++)
    {
        rig.Second();
    }
    CHECK(First(rig.hub)["state"] == "ready");
    CHECK(rig.platform.hid->Count(0x1A) == 1);       // the new handle was told the hand-back speeds
}

TEST(hub_a_picture_goes_back_up_after_a_reconnect)
{
    Rig rig;
    rig.On();
    rig.Show();

    rig.platform.hid->replies.clear();
    for(int i = 0; i < 12; i++)
    {
        rig.Second();
    }
    CHECK(rig.platform.opens == 2);
    CHECK(!rig.platform.bulk->writes.empty());
}

TEST(hub_the_same_cooler_on_another_port_is_opened_again)
{
    Rig rig;
    rig.platform.present[0].place = "another path";
    rig.hub.Rescan();
    CHECK(rig.platform.opens == 2);
}

TEST(hub_a_screen_another_app_held_is_tried_again)
{
    Folder       folder;
    FakePlatform platform;
    platform.with_bulk = false;
    CoolerHub hub(platform, folder.path);
    hub.Rescan();
    hub.Tick();
    CHECK(First(hub)["screen"]["available"] == false);

    hub.Rescan();                                    // still held: the cooler stays as it was
    CHECK(First(hub)["state"] == "ready" && First(hub)["screen"]["available"] == false);

    platform.with_bulk = true;
    hub.Rescan();
    hub.Tick();
    CHECK(First(hub)["state"] == "ready" && First(hub)["screen"]["available"] == true);
}

TEST(hub_two_identical_coolers_are_both_found)
{
    Folder       folder;
    FakePlatform platform;
    platform.present = {{kKey, {kVendorId, 0x1BCB}, "b"}, {kKey, {kVendorId, 0x1BCB}, "a"}};
    CoolerHub hub(platform, folder.path);
    hub.Rescan();
    hub.Tick();

    const json list = Ask(hub, {{"cmd", "list"}})["coolers"];
    CHECK(list.size() == 2);
    CHECK(list[0]["key"] == kKey && list[1]["key"] == std::string(kKey) + "-2");

    hub.Rescan();
    CHECK(platform.opens == 2);
}

TEST(hub_setting_only_the_fan_leaves_the_pump_following_the_coolant)
{
    Rig rig;
    rig.On();

    rig.hub.SetFanPercent(std::string(kKey) + ":fan", 50);
    CHECK(rig.platform.hid->writes.back() == SetDuties(60, 50));

    rig.Coolant(45);
    rig.Second();
    CHECK(rig.platform.hid->writes.back() == SetDuties(100, 50));
}

TEST(hub_closing_tries_again_when_the_cooler_does_not_take_it)
{
    Rig rig;
    rig.On();
    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 50);
    rig.platform.hid->failing_writes = 2;
    rig.hub.Close();
    CHECK(rig.platform.hid->writes.back() == SetDuties(60, 35));
}

TEST(hub_a_cooler_left_loud_comes_back_down_after_a_restart)
{
    Rig rig;
    rig.On();
    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 70);
    Ask(rig.hub, {{"cmd", "control"}, {"key", kKey}, {"on", false}});
    rig.Coolant(38);
    rig.Second();
    rig.hub.Close();

    // Cool again and still at the cautious speeds it was left with
    FakePlatform again;
    again.pump_duty = 92;
    again.fan_duty  = 87;
    CoolerHub hub(again, rig.folder.path);
    hub.Rescan();
    hub.Tick();
    CHECK(First(hub)["control"] == false);
    CHECK(again.hid->Count(0x1A) > 0 && again.hid->writes.back() == SetDuties(60, 35));
}

TEST(hub_a_cooler_something_else_set_meanwhile_is_left_alone_after_a_restart)
{
    Rig rig;
    rig.On();
    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 70);
    Ask(rig.hub, {{"cmd", "control"}, {"key", kKey}, {"on", false}});
    rig.hub.Close();

    FakePlatform again;
    again.pump_duty = 45;
    again.fan_duty  = 50;
    CoolerHub hub(again, rig.folder.path);
    hub.Rescan();
    for(int second = 0; second < 5; second++)
    {
        hub.Tick();
        again.Advance(std::chrono::seconds(1));
    }
    CHECK(again.hid->Count(0x1A) == 0);
}

TEST(hub_lets_go_once_another_program_sets_the_speeds)
{
    Rig rig;
    rig.On();
    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 70);
    Ask(rig.hub, {{"cmd", "control"}, {"key", kKey}, {"on", false}});
    rig.Second();

    // One odd reading is not another program
    rig.platform.hid->RunAt(45, 50);
    rig.Second();
    rig.platform.hid->RunAt(60, 35);
    rig.Second();
    rig.Coolant(40);
    rig.Second();
    CHECK(rig.platform.hid->writes.back() == SetDuties(80, 68));

    const int before = rig.platform.hid->Count(0x1A);
    rig.platform.hid->RunAt(45, 50);
    for(int second = 0; second < 5; second++)
    {
        rig.Second();
    }
    rig.Coolant(45);
    rig.Second();
    rig.hub.Close();
    CHECK(rig.platform.hid->Count(0x1A) == before);
}

TEST(hub_the_same_speed_is_sent_once_and_put_back_when_it_was_changed)
{
    Rig rig;
    rig.On();
    for(int second = 0; second < 10; second++)
    {
        rig.hub.SetFanPercent(std::string(kKey) + ":pump", 70);
        rig.hub.SetFanPercent(std::string(kKey) + ":fan", 40);
        rig.Second();
    }
    CHECK(rig.platform.hid->Count(0x1A) == 2);

    rig.platform.hid->RunAt(20, 20);
    rig.Second();
    rig.hub.SetFanPercent(std::string(kKey) + ":pump", 70);
    CHECK(rig.platform.hid->writes.back() == SetDuties(70, 40));
}

TEST(hub_a_stuck_screen_does_not_hold_up_the_fans)
{
    Rig rig;
    rig.On();
    Ask(rig.hub, Picture());

    std::promise<void> stuck;
    std::promise<void> let_go;
    rig.platform.bulk->during_write = [&] { stuck.set_value(); let_go.get_future().wait(); };

    std::thread worker([&] { rig.hub.Tick(); });
    stuck.get_future().wait();

    std::future<size_t> fans = std::async(std::launch::async, [&]
    {
        rig.hub.SetFanPercent(std::string(kKey) + ":pump", 70);
        return rig.hub.FanChannels().size();
    });
    CHECK(fans.wait_for(std::chrono::seconds(5)) == std::future_status::ready);

    let_go.set_value();
    worker.join();
    CHECK(fans.get() == 2);
    CHECK(rig.platform.hid->Count(0x1A) == 1);
}

TEST(hub_a_screen_that_keeps_failing_is_tried_less_often)
{
    Rig rig;
    rig.On();
    rig.platform.bulk->works = false;
    Ask(rig.hub, Picture());

    for(int i = 0; i < 600; i++)
    {
        rig.Second();
    }
    CHECK(rig.platform.bulk->writes.size() > 5 && rig.platform.bulk->writes.size() < 25);
}

TEST(hub_a_new_choice_is_tried_at_once)
{
    Rig rig;
    rig.On();
    rig.platform.bulk->works = false;
    Ask(rig.hub, Picture());
    for(int i = 0; i < 100; i++)
    {
        rig.Second();
    }
    CHECK(rig.platform.hid->shown == 0);

    rig.platform.bulk->works = true;
    Ask(rig.hub, Picture());
    rig.Second();
    CHECK(rig.platform.hid->shown == 1);
}

TEST(hub_survives_badly_formed_messages)
{
    Rig rig;
    rig.On();

    for(const char* bad : {"", "{}", "[]", "nonsense", "{\"cmd\":1}", "{\"cmd\":\"list\",\"key\":[]}", "{\"cmd\":\"control\",\"key\":7}",
                           "{\"cmd\":\"control\",\"key\":\"ryujin3-1bcb-test\",\"on\":\"yes\"}",
                           "{\"cmd\":\"face\",\"key\":\"ryujin3-1bcb-test\",\"face\":{}}",
                           "{\"cmd\":\"gif\",\"key\":\"ryujin3-1bcb-test\",\"data\":1}",
                           "{\"cmd\":\"picture\",\"key\":\"ryujin3-1bcb-test\",\"rgba\":null}"})
    {
        CHECK(json::parse(rig.hub.Handle(bad)).contains("ok"));
    }
    CHECK(First(rig.hub)["control"] == true);
}

TEST(hub_ignores_settings_of_the_wrong_kind)
{
    Folder folder;
    std::filesystem::create_directories(folder.path);
    std::ofstream(folder.path / "coolers.json") << "{\"" << kKey << "\":{\"control\":\"yes\",\"mode\":5,\"face\":\"../x\",\"fit\":[],\"accent\":null}}";

    FakePlatform platform;
    CoolerHub    hub(platform, folder.path);
    hub.Rescan();
    hub.Tick();
    CHECK(First(hub)["control"] == false && First(hub)["mode"] == "builtin" && First(hub)["face"] == "temps");
}

TEST(hub_a_new_gif_replaces_the_old_one)
{
    Rig rig;
    rig.On();

    const std::vector<uint8_t> gif = {'G', 'I', 'F', '8', '9', 'a', 1, 2, 3};
    Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(gif)}});
    const json first = json::parse(rig.hub.PlayerScript({50.0, std::nullopt}))["screens"][0]["gif_version"];
    Ask(rig.hub, {{"cmd", "gif"}, {"key", kKey}, {"data", EncodeBase64(gif)}});
    CHECK(json::parse(rig.hub.PlayerScript({50.0, std::nullopt}))["screens"][0]["gif_version"] != first);
}

TEST(hub_unknown_devices_are_ignored)
{
    Folder       folder;
    FakePlatform platform;
    platform.present = {{"other", {0x1234, 0x5678}, "path"}};
    CoolerHub hub(platform, folder.path);
    hub.Rescan();

    CHECK(First(hub).is_null());
    CHECK(platform.opens == 0);
}

TEST(base64_decodes_and_rejects_bad_text)
{
    CHECK(DecodeBase64("").value().empty());
    CHECK(DecodeBase64("TQ==").value() == std::vector<uint8_t>({'M'}));
    CHECK(DecodeBase64("TWE=").value() == std::vector<uint8_t>({'M', 'a'}));
    CHECK(DecodeBase64("TWFu").value() == std::vector<uint8_t>({'M', 'a', 'n'}));
    CHECK(!DecodeBase64("TWF").has_value());
    CHECK(!DecodeBase64("T=Fu").has_value());
    CHECK(!DecodeBase64("TW=u").has_value());
    CHECK(!DecodeBase64("TQ==TWFu").has_value());
    CHECK(!DecodeBase64("TW!u").has_value());
}

TEST(hub_warns_when_the_pump_stops_and_when_the_liquid_runs_hot)
{
    Rig rig;
    CHECK(First(rig.hub)["alert"] == "");

    rig.PumpStopped();
    for(int second = 0; second < 12; second++) rig.Second();
    CHECK(First(rig.hub)["alert"] == "pump_stopped");

    rig.Coolant(30);
    rig.Second();
    CHECK(First(rig.hub)["alert"] == "");

    rig.Coolant(58);
    for(int second = 0; second < 32; second++) rig.Second();
    CHECK(First(rig.hub)["alert"] == "liquid_hot");
}
