// An animation made ready for one screen: every frame already at the screen's
// own size, as a JPEG, with how long it stays. The app makes it from any GIF;
// the player only has to read it.
//
//   "TSC1", then per frame: milliseconds (4 bytes), length (4 bytes), JPEG
//   (numbers are little endian)
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace aio
{

struct ClipFrame
{
    size_t                    at    = 0;    // of its JPEG in the clip
    size_t                    size  = 0;
    std::chrono::milliseconds delay{0};
};

// Empty: not a clip, or a damaged one
std::vector<ClipFrame> ReadClip(const std::vector<uint8_t>& clip);

std::vector<uint8_t> NewClip();
void AddToClip(std::vector<uint8_t>& clip, const uint8_t* jpeg, size_t size, std::chrono::milliseconds delay);

// Which frames a screen that takes one every `shortest` can show, and for how
// long each: the rest are left out, and the whole keeps its length
struct KeptFrame
{
    size_t                    index = 0;
    std::chrono::milliseconds delay{0};
};
std::vector<KeptFrame> KeepFrames(const std::vector<std::chrono::milliseconds>& delays, std::chrono::milliseconds shortest);

} // namespace aio
