/*---------------------------------------------------------*\
| The fans' part of a profile                               |
\*---------------------------------------------------------*/

#include "TrapShackFanProfile.h"

#include <cstdio>
#include <string>

using nlohmann::json;
using namespace TrapShackFanProfile;

static int failures = 0;

static void Check(const char* what, bool ok)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}

static json Fan(const std::string& id, const std::string& mode, const std::string& preset = "balanced", const std::string& source = "max")
{
    return(json{ { "id", id }, { "name", "Fan" }, { "rpm", 900 }, { "percent", 40 }, { "mode", mode }, { "preset", preset }, { "source", source },
                 { "fixed", 50 }, { "curve", json::array() } });
}

static json Status(const std::string& preset, const json& fans)
{
    return(json{ { "ok", true }, { "ready", true }, { "enabled", true }, { "preset", preset }, { "sync_rpm", false }, { "cpu", 50 }, { "fans", fans } });
}

int main()
{
    const json balanced = Status("balanced", { Fan("a", "preset"), Fan("b", "preset") });
    const json quiet    = Status("quiet",    { Fan("a", "preset", "quiet"), Fan("b", "preset", "quiet") });

    /* What is kept */
    json off = quiet;
    off["enabled"] = false;
    json starting = quiet;
    starting["ready"] = false;
    Check("nothing is kept while fan control is off",        Keep(off).is_null());
    Check("nothing is kept while it is starting",            Keep(starting).is_null());
    Check("nothing is kept without an answer",               Keep(json()).is_null() && Keep(json::object()).is_null());
    Check("the preset is kept",                              Keep(quiet)["preset"] == "quiet");
    Check("readings are not",                                Keep(quiet).dump().find("rpm\":9") == std::string::npos && !Keep(quiet).contains("cpu"));

    /* Presets */
    Check("nothing to do when it is so already",             Commands(Keep(quiet), quiet).empty());
    const std::vector<json> to_quiet = Commands(Keep(quiet), balanced);
    Check("another preset is one command",                   to_quiet.size() == 1 && to_quiet[0] == json({ { "cmd", "set" }, { "preset", "quiet" } }));
    Check("a profile never switches fan control on",         Commands(Keep(quiet), off).empty());
    Check("nor speaks to fans that don't answer",            Commands(Keep(quiet), json()).empty());

    /* A cooler with a preset of its own */
    const json mixed = Status("balanced", { Fan("a", "preset"), Fan("pump", "preset", "performance", "liquid") });
    json       plain = Status("quiet",    { Fan("a", "preset", "quiet"), Fan("pump", "preset", "quiet", "liquid") });
    const std::vector<json> to_mixed = Commands(Keep(mixed), plain);
    Check("a cooler's own preset comes back after the main one", to_mixed.size() == 2 && to_mixed[0]["preset"] == "balanced"
          && to_mixed[1] == json({ { "cmd", "set" }, { "fan", { { "id", "pump" }, { "preset", "performance" } } } }));

    /* A pump: no preset for the fans touches it, and only the user switches it */
    json pump = Fan("pump", "preset", "balanced", "liquid");
    pump["part"]  = true;
    pump["level"] = 55;
    json louder = pump;
    louder["preset"] = "performance";
    louder["level"]  = 0;
    const std::vector<json> to_pump = Commands(Keep(Status("quiet", { Fan("a", "preset", "quiet"), pump })), Status("balanced", { Fan("a", "preset"), louder }));
    Check("a pump's own quiet speed comes back",             to_pump.size() == 2
          && to_pump[1] == json({ { "cmd", "set" }, { "fan", { { "id", "pump" }, { "preset", "balanced" }, { "level", 55 } } } }));
    Check("another preset for the fans asks nothing of it",  Commands(Keep(Status("quiet", json::array({ pump }))), Status("balanced", json::array({ pump }))).size() == 1);
    json board_pump = pump;
    board_pump["mode"] = "auto";
    Check("a profile never switches a pump on or off",       Commands(Keep(Status("quiet", json::array({ pump }))), Status("quiet", json::array({ board_pump }))).empty()
          && Commands(Keep(Status("quiet", json::array({ board_pump }))), Status("quiet", json::array({ pump }))).empty());

    /* A fan the motherboard runs */
    const json board = Status("quiet", { Fan("a", "auto", "quiet"), Fan("b", "preset", "quiet") });
    const std::vector<json> to_board = Commands(Keep(board), balanced);
    Check("a fan left to the motherboard goes back to it",   to_board.size() == 2 && to_board[1]["fan"] == json({ { "id", "a" }, { "mode", "auto" } }));
    const std::vector<json> from_board = Commands(Keep(quiet), board);
    Check("and is taken back from it",                       from_board.size() == 1 && from_board[0]["fan"] == json({ { "id", "a" }, { "mode", "preset" } }));

    /* Fans with settings of their own */
    json curve = Fan("a", "curve", "balanced", "gpu");
    curve["curve"] = json::array({ json::array({ 30, 20 }), json::array({ 80, 100 }) });
    json fixed = Fan("b", "fixed");
    fixed["fixed"] = 65;
    const json own = Status("custom", { curve, fixed, Fan("c", "preset", "balanced") });
    json       now = Status("balanced", { Fan("a", "preset"), Fan("b", "preset"), Fan("c", "preset") });
    const std::vector<json> to_own = Commands(Keep(own), now);
    Check("Custom comes first, then every fan",              to_own.size() == 4 && to_own[0]["preset"] == "custom");
    Check("an own curve comes back with what it follows",    to_own.size() == 4 && to_own[1]["fan"]["mode"] == "curve"
          && to_own[1]["fan"]["curve"] == curve["curve"] && to_own[1]["fan"]["source"] == "gpu");
    Check("a fixed speed comes back",                        to_own.size() == 4 && to_own[2]["fan"]["mode"] == "fixed" && to_own[2]["fan"]["fixed"] == 65);
    Check("a fan on its preset does not get an old setting", to_own.size() == 4 && to_own[3]["fan"]["mode"] == "preset" && to_own[3]["fan"]["preset"] == "balanced");
    Check("the same own settings need nothing",              Commands(Keep(own), own).empty());
    json faster = own;
    faster["fans"][1]["fixed"] = 90;
    const std::vector<json> slower = Commands(Keep(own), faster);
    Check("one changed fan is one command",                  slower.size() == 1 && slower[0]["fan"]["id"] == "b" && slower[0]["fan"]["fixed"] == 65);

    /* What a fan follows, and matched speeds */
    json follows = quiet;
    follows["fans"][0]["source"] = "cpu";
    const std::vector<json> to_cpu = Commands(Keep(follows), quiet);
    Check("what a fan follows comes back",                   to_cpu.size() == 1 && to_cpu[0]["fan"] == json({ { "id", "a" }, { "source", "cpu" } }));
    json matched = quiet;
    matched["sync_rpm"] = true;
    const std::vector<json> to_matched = Commands(Keep(matched), quiet);
    Check("matched speeds come back",                        to_matched.size() == 1 && to_matched[0] == json({ { "cmd", "set" }, { "sync_rpm", true } }));

    /* Fans come and go */
    json fewer = own;
    fewer["fans"].erase(0);
    Check("a fan that is gone is skipped",                   Commands(Keep(own), fewer).empty());
    Check("a new fan is left alone",                         Commands(Keep(fewer), own).empty());

    /* A settings file someone changed by hand */
    Check("nonsense asks for nothing",                       Commands(json("x"), quiet).empty() && Commands(json{ { "preset", 5 } }, quiet).empty()
          && Commands(json{ { "preset", "warp" }, { "fans", 3 } }, quiet).empty() && Commands(json{ { "preset", "quiet" }, { "fans", { 1, json{ { "id", 2 } } } } }, quiet).empty());
    json broken = Keep(own);
    broken["fans"][0]["curve"] = json::array({ 1 });
    Check("a broken curve leaves its fan alone",             Commands(broken, faster).size() == 1);

    std::printf(failures ? "FAILURES %d\n" : "all fan profile tests passed\n", failures);
    return(failures != 0);
}
