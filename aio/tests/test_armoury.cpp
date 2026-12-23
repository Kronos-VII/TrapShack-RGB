// Pausing Armoury Crate, with a pretend one.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "TrapShackArmoury.h"
#include "check.h"

using namespace aio;

namespace
{

class FakeArmoury : public ArmouryCrate
{
public:
    bool running  = true;
    bool checking = true;           // its update checker
    int  stops    = 0;
    int  starts   = 0;
    int  checks   = 0;
    std::string asked = "20261221164414";

    bool Running(bool spare_checker) override { return running || (checking && !spare_checker); }
    void Stop(bool spare_checker) override    { running = false; checking = checking && spare_checker; stops++; }
    void Start() override                     { running = checking = true; starts++; }
    void StartChecker() override              { checking = true; checks++; }
    std::string LastAsked() override          { return asked; }
};

} // namespace

TEST(armoury_is_left_alone_until_asked)
{
    FakeArmoury  armoury;
    ArmouryPause pause(armoury);

    pause.Tend(false);
    armoury.running = armoury.checking = false;     // one the user closed is not opened for them either
    pause.Tend(false);
    CHECK(armoury.stops == 0 && armoury.starts == 0);
}

TEST(armoury_is_stopped_and_stays_stopped)
{
    FakeArmoury  armoury;
    ArmouryPause pause(armoury);

    pause.Tend(true);
    pause.Tend(true);
    CHECK(armoury.stops == 1);

    armoury.running = true;         // something started it again
    pause.Tend(true);
    CHECK(armoury.stops == 2 && armoury.starts == 0);
}

TEST(armoury_comes_back_once)
{
    FakeArmoury  armoury;
    ArmouryPause pause(armoury);

    pause.Tend(true);
    pause.Tend(false);
    pause.Tend(false);
    CHECK(armoury.starts == 1 && armoury.running);
}

TEST(only_its_update_checker_runs_during_a_check)
{
    FakeArmoury  armoury;
    ArmouryPause pause(armoury);

    pause.Tend(true);
    CHECK(!armoury.running && !armoury.checking);

    pause.Tend(true, true);
    pause.Tend(true, true);
    CHECK(armoury.checks == 1 && armoury.checking && !armoury.running);

    armoury.running = true;         // the checker started the rest: that still has to stay away
    pause.Tend(true, true);
    CHECK(!armoury.running && armoury.checking);

    pause.Tend(true);               // over: it is paused again as well
    CHECK(!armoury.checking && armoury.starts == 0);

    pause.Tend(true, true);         // and can be asked once more
    CHECK(armoury.checks == 2);
}

TEST(a_check_ends_when_asus_has_answered)
{
    FakeArmoury  armoury;
    ArmouryPause pause(armoury);

    CHECK(!pause.Tend(true) && !pause.Tend(true, true) && !pause.Tend(true, true));

    armoury.asked = "";                 // being written
    CHECK(!pause.Tend(true, true));
    armoury.asked = "20261222230712";
    CHECK(pause.Tend(true, true));

    CHECK(!pause.Tend(true));           // over
    CHECK(!pause.Tend(true, true));     // the next one waits for a newer answer
    armoury.asked = "20261223230901";
    CHECK(pause.Tend(true, true));
}

TEST(when_asus_was_asked)
{
    std::string wide = "\xFF\xFE";
    for(char c : std::string("[DataConfig]\r\nSyncTime=20261221164414\r\n"))
    {
        wide += c;
        wide += '\0';
    }
    CHECK(AskedIn(wide) == "20261221164414");       // as its checker writes it
    CHECK(AskedIn("SyncTime=20261221164414") == "20261221164414");
    CHECK(AskedIn("").empty() && AskedIn("[DataConfig]").empty());
    CHECK(AskedIn("SyncTime=2026122116").empty() && AskedIn("SyncTime=soon, I am sure").empty());
}

TEST(a_check_without_a_pause_changes_nothing)
{
    FakeArmoury  armoury;
    ArmouryPause pause(armoury);

    CHECK(!pause.Tend(false, true));
    CHECK(armoury.stops == 0 && armoury.starts == 0 && armoury.checks == 0);
}
