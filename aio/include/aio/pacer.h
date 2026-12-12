// When each frame of a GIF is due, and whether it is worth showing. Frames are
// timed from each other, not from when they were looked at, so a GIF plays at
// its own speed; one too fast for a screen loses frames instead of slowing down.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <chrono>
#include <optional>

#include "aio/types.h"

namespace aio
{

class FramePacer
{
public:
    static constexpr std::chrono::milliseconds kShortest{25};      // what these screens keep up with
    static constexpr std::chrono::milliseconds kUnset{10};         // a delay up to this means "no speed given"
    static constexpr std::chrono::milliseconds kNoSpeed{100};      // and plays like this, as browsers do
    static constexpr std::chrono::milliseconds kStopped{500};      // this far behind: carry on from now

    bool Due(Clock::time_point now) const { return !next_ || now >= *next_; }

    // When the next frame is due; now if none was played yet
    Clock::time_point Next(Clock::time_point now) const { return next_.value_or(now); }

    // The next frame was read: should it go on the screen?
    bool Take(std::chrono::milliseconds delay, Clock::time_point now)
    {
        const Clock::time_point due = (next_ && now - *next_ < kStopped) ? *next_ : now;
        next_ = due + (delay <= kUnset ? kNoSpeed : delay);

        if(shown_ && now - *shown_ < kNoSpeed && (*next_ <= now || due - *shown_ < kShortest))
        {
            return false;
        }

        shown_ = due;
        return true;
    }

private:
    std::optional<Clock::time_point> next_;
    std::optional<Clock::time_point> shown_;
};

} // namespace aio
