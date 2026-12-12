// Animations made ready for a screen.
// SPDX-License-Identifier: GPL-2.0-or-later
#include <numeric>

#include "aio/clip.h"
#include "check.h"

using namespace aio;
using std::chrono::milliseconds;

TEST(clip_reads_back_what_was_put_in)
{
    const std::vector<uint8_t> first{0xFF, 0xD8, 0xFF, 1}, second{0xFF, 0xD8, 0xFF, 2, 3};
    std::vector<uint8_t>       clip = NewClip();
    CHECK(ReadClip(clip).empty());

    AddToClip(clip, first.data(), first.size(), milliseconds(40));
    AddToClip(clip, second.data(), second.size(), milliseconds(70000));

    const std::vector<ClipFrame> frames = ReadClip(clip);
    CHECK(frames.size() == 2);
    CHECK(frames[0].size == 4 && clip[frames[0].at + 3] == 1 && frames[0].delay == milliseconds(40));
    CHECK(frames[1].size == 5 && clip[frames[1].at + 4] == 3 && frames[1].delay == milliseconds(70000));
}

TEST(clip_that_is_damaged_is_refused)
{
    const std::vector<uint8_t> jpeg(20, 7);
    std::vector<uint8_t>       clip = NewClip();
    AddToClip(clip, jpeg.data(), jpeg.size(), milliseconds(40));

    for(size_t size = 0; size < clip.size(); size++)
    {
        CHECK(ReadClip(std::vector<uint8_t>(clip.begin(), clip.begin() + static_cast<std::ptrdiff_t>(size))).empty());
    }
    clip[8] = clip[9] = clip[10] = clip[11] = 0xFF;
    CHECK(ReadClip(clip).empty());
    CHECK(ReadClip({'G', 'I', 'F', '8', '9', 'a', 1, 2, 3, 4, 5, 6}).empty());
}

TEST(clip_keeps_the_frames_a_screen_can_show_and_its_length)
{
    // 50 a second on a screen that takes twelve
    const std::vector<milliseconds> fast(100, milliseconds(20));
    const std::vector<KeptFrame>    kept  = KeepFrames(fast, milliseconds(80));
    const auto                      total = [](const std::vector<KeptFrame>& frames)
    { return std::accumulate(frames.begin(), frames.end(), milliseconds(0), [](milliseconds sum, const KeptFrame& f) { return sum + f.delay; }); };

    CHECK(kept.size() == 25 && kept[1].index == 4 && kept[1].delay == milliseconds(80));
    CHECK(total(kept) == milliseconds(2000));

    // Slow enough already: all of it, and no speed given means ten a second
    const std::vector<KeptFrame> slow = KeepFrames({milliseconds(0), milliseconds(40)}, milliseconds(25));
    CHECK(slow.size() == 2 && slow[0].delay == milliseconds(100) && slow[1].delay == milliseconds(40));
    CHECK(KeepFrames({}, milliseconds(25)).empty());
}
