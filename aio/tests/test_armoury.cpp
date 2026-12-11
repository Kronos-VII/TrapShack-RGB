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
    bool running = true;
    int  stops   = 0;
    int  starts  = 0;

    bool Running() override { return running; }
    void Stop() override    { running = false; stops++; }
    void Start() override   { running = true; starts++; }
};

} // namespace

TEST(armoury_is_left_alone_until_asked)
{
    FakeArmoury  armoury;
    ArmouryPause pause(armoury);

    pause.Tend(false);
    armoury.running = false;        // one the user closed is not opened for them either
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
