// The hub with a Turzx screen: no cooler, only USB, and shared with its own app.
// SPDX-License-Identifier: GPL-2.0-or-later
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

#include "TrapShackCoolerHub.h"
#include "aio/turzx.h"
#include "check.h"
#include "nlohmann/json.hpp"

using namespace aio;
using json = nlohmann::json;

namespace
{

const char* const kTurzx = "1cbe-0088-test";

struct Glass
{
    std::atomic<int>  pictures{0};
    std::atomic<bool> open{false};
    std::atomic<bool> works{true};
};

class Usb : public BulkChannel
{
public:
    explicit Usb(Glass& new_glass) : glass(new_glass) { glass.open = true; }
    ~Usb() override { glass.open = false; }

    bool Write(const std::vector<uint8_t>& data, std::chrono::milliseconds) override
    {
        glass.pictures += data.size() > 512 ? 1 : 0;
        return glass.works;
    }
    std::optional<std::vector<uint8_t>> Read(std::chrono::milliseconds timeout) override
    {
        return timeout > std::chrono::milliseconds(1) ? std::optional<std::vector<uint8_t>>(std::vector<uint8_t>(512, 0)) : std::nullopt;
    }
    std::string Product() override { return "TURZX1.0"; }

private:
    Glass& glass;
};

class OnePlatform : public Platform
{
public:
    Glass             glass;
    bool              in_use = false;       // its own app holds it
    Clock::time_point now{};

    std::vector<Candidate> Scan(const Registry&) override { return {{kTurzx, {0x1CBE, 0x0088}, "usb"}}; }

    std::optional<Ports> Open(const Candidate&) override
    {
        if(in_use)
        {
            return std::nullopt;
        }
        Ports ports;
        ports.bulk = std::make_unique<Usb>(glass);
        return ports;
    }

    std::vector<uint8_t> Jpeg(const Frame&, int) override { return std::vector<uint8_t>(100, 1); }
    void                 Pause(std::chrono::milliseconds) override {}
    Clock::time_point    Now() override { return now; }
};

struct Rig
{
    std::filesystem::path folder = std::filesystem::temp_directory_path() / "trapshack-hub-test-turzx";
    OnePlatform           platform;
    CoolerHub             hub{platform, (std::filesystem::remove_all(folder), folder)};

    Rig() { hub.Rescan(); Run(); }
    ~Rig() { hub.Close(); std::filesystem::remove_all(folder); }

    json Ask(const json& request) { return json::parse(hub.Handle(request.dump())); }
    json Screen() { return Ask({{"cmd", "list"}})["coolers"][0]; }
    void Control(bool on) { Ask({{"cmd", "control"}, {"key", kTurzx}, {"on", on}}); Run(); }

    void Run(int seconds = 1)
    {
        for(int i = 0; i < seconds * 10; i++)
        {
            platform.now += std::chrono::milliseconds(100);
            hub.Tick();
        }
    }

    void Wait(int pictures)
    {
        for(int i = 0; i < 2000 && platform.glass.pictures < pictures; i++)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        CHECK(platform.glass.pictures == pictures);
    }
};

} // namespace

TEST(hub_leaves_a_turzx_to_its_own_app_until_switched_on)
{
    Rig rig;
    CHECK(!rig.platform.glass.open);

    const json screen = rig.Screen();
    CHECK(screen["state"] == "standby" && screen["turn"] == 90 && screen["mode"] == "face");
    CHECK(!screen.contains("pump_floor"));
    CHECK(!rig.hub.PlayerWanted());
}

TEST(hub_runs_a_turzx_and_stays_connected)
{
    Rig rig;
    rig.Control(true);
    rig.Run(30);

    CHECK(rig.Screen()["state"] == "ready" && rig.Screen()["firmware"] == "TURZX1.0");
    CHECK(rig.hub.FanChannels().empty());

    // On its side it is drawn 1920 wide, and sent as the panel is built
    const json script = json::parse(rig.hub.PlayerScript({}));
    CHECK(script["screens"][0]["width"] == 1920 && script["screens"][0]["height"] == 480);
    rig.hub.PlayerFrame(kTurzx, Frame(1920, 480));
    rig.Run();
    rig.Wait(1);
}

TEST(hub_frees_a_turzx_when_switched_off)
{
    Rig rig;
    rig.Control(true);
    rig.hub.PlayerFrame(kTurzx, Frame(1920, 480));
    rig.Run();
    rig.Wait(1);

    rig.Control(false);
    rig.Wait(2);        // black
    CHECK(!rig.platform.glass.open && rig.Screen()["state"] == "standby");
}

TEST(hub_takes_a_turzx_over_once_its_own_app_lets_go)
{
    Rig rig;
    rig.platform.in_use = true;
    rig.Control(true);
    rig.Run(10);
    CHECK(rig.Screen()["state"] == "no_access");

    rig.platform.in_use = false;
    rig.Run(6);
    CHECK(rig.Screen()["state"] == "ready");
}

TEST(hub_opens_a_turzx_again_after_it_stopped_taking_pictures)
{
    Rig rig;
    rig.Control(true);
    rig.platform.glass.works = false;

    bool closed = false;
    for(int i = 0; i < 400 && !closed; i++)
    {
        rig.hub.PlayerFrame(kTurzx, Frame(1920, 480));
        rig.Run();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        closed = rig.Screen()["state"] != "ready";
    }
    CHECK(closed);
    CHECK(rig.Screen()["screen_taken"] == false);

    rig.platform.glass.works    = true;
    rig.platform.glass.pictures = 0;
    rig.Run(10);
    CHECK(rig.Screen()["state"] == "ready");
    rig.Wait(1);        // it may have lost power: what was up goes up again, once
}

TEST(hub_sends_the_app_a_small_copy_of_a_big_screen)
{
    Rig rig;
    rig.Control(true);
    rig.hub.PlayerFrame(kTurzx, Frame(1920, 480));
    rig.Run();

    const json shown = rig.Ask({{"cmd", "shown"}, {"key", kTurzx}});
    CHECK(shown["width"] == 960 && shown["height"] == 240);
}
