// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/pacer.h"
#include "check.h"

using namespace aio;

namespace
{
using Ms = std::chrono::milliseconds;

struct Played
{
    int shown = 0;
    int taken = 0;
};

// Plays frames of one length for a second, looking every `step`
Played Second(Ms delay, Ms step)
{
    FramePacer        pacer;
    Played            played;
    Clock::time_point start{};

    for(Ms at{0}; at < Ms(1000); at += step)
    {
        while(pacer.Due(start + at))
        {
            played.taken++;
            played.shown += pacer.Take(delay, start + at) ? 1 : 0;
        }
    }
    return played;
}
} // namespace

TEST(pacer_keeps_the_speed_of_the_gif_however_late_it_looks)
{
    // 40 ms frames looked at every 15 ms: adding up the lateness would lose one in ten
    const Played played = Second(Ms(40), Ms(15));
    CHECK(played.taken >= 24 && played.taken <= 26 && played.shown == played.taken);
}

TEST(pacer_drops_frames_of_a_gif_too_fast_for_the_screen)
{
    const Played played = Second(Ms(20), Ms(1));
    CHECK(played.taken == 50);      // the right speed
    CHECK(played.shown == 25);      // at a rate the screen keeps up with
}

TEST(pacer_a_gif_without_a_speed_plays_at_ten_a_second)
{
    CHECK(Second(Ms(0), Ms(1)).taken == 10);
    CHECK(Second(Ms(10), Ms(1)).taken == 10);
}

TEST(pacer_carries_on_from_now_after_a_long_stop)
{
    FramePacer        pacer;
    Clock::time_point start{};
    CHECK(pacer.Take(Ms(40), start));

    // Asleep for a minute: no rush through the missed frames
    const Clock::time_point later = start + std::chrono::minutes(1);
    CHECK(pacer.Due(later) && pacer.Take(Ms(40), later));
    CHECK(!pacer.Due(later + Ms(39)) && pacer.Due(later + Ms(40)));
}

TEST(pacer_still_shows_something_when_decoding_is_too_slow)
{
    FramePacer        pacer;
    Clock::time_point now{};
    int               shown = 0;
    for(int i = 0; i < 50; i++, now += Ms(60))     // each frame takes 60 ms to read and lasts 40
    {
        shown += pacer.Take(Ms(40), now) ? 1 : 0;
    }
    CHECK(shown >= 20);
}
