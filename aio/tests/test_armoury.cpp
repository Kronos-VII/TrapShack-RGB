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

    bool Running(bool spare_checker) override { return running || (checking && !spare_checker); }
    void Stop(bool spare_checker) override    { running = false; checking = checking && spare_checker; stops++; }
    void Start() override                     { running = checking = true; starts++; }
    void StartChecker() override              { checking = true; checks++; }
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

TEST(a_check_without_a_pause_changes_nothing)
{
    FakeArmoury  armoury;
    ArmouryPause pause(armoury);

    pause.Tend(false, true);
    CHECK(armoury.stops == 0 && armoury.starts == 0 && armoury.checks == 0);
}
