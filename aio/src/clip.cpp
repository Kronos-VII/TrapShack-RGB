// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/clip.h"

#include <algorithm>
#include <array>

#include "aio/pacer.h"

namespace aio
{

namespace
{
constexpr std::array<uint8_t, 4> kMagic{'T', 'S', 'C', '1'};
constexpr size_t                 kHeader = 8;

uint32_t Number(const std::vector<uint8_t>& clip, size_t at)
{
    return static_cast<uint32_t>(clip[at]) | static_cast<uint32_t>(clip[at + 1]) << 8 | static_cast<uint32_t>(clip[at + 2]) << 16 | static_cast<uint32_t>(clip[at + 3]) << 24;
}

void AddNumber(std::vector<uint8_t>& clip, uint32_t number)
{
    for(int shift = 0; shift < 32; shift += 8)
    {
        clip.push_back(static_cast<uint8_t>(number >> shift));
    }
}
} // namespace

std::vector<ClipFrame> ReadClip(const std::vector<uint8_t>& clip)
{
    if(clip.size() < kMagic.size() || !std::equal(kMagic.begin(), kMagic.end(), clip.begin()))
    {
        return {};
    }

    std::vector<ClipFrame> frames;
    for(size_t at = kMagic.size(); at < clip.size();)
    {
        if(clip.size() - at < kHeader)
        {
            return {};
        }
        const ClipFrame frame{at + kHeader, Number(clip, at + 4), std::chrono::milliseconds(Number(clip, at))};
        if(frame.size == 0 || frame.size > clip.size() - frame.at)
        {
            return {};
        }
        frames.push_back(frame);
        at = frame.at + frame.size;
    }
    return frames;
}

std::vector<uint8_t> NewClip()
{
    return {kMagic.begin(), kMagic.end()};
}

void AddToClip(std::vector<uint8_t>& clip, const uint8_t* jpeg, size_t size, std::chrono::milliseconds delay)
{
    AddNumber(clip, static_cast<uint32_t>(delay.count()));
    AddNumber(clip, static_cast<uint32_t>(size));
    clip.insert(clip.end(), jpeg, jpeg + size);
}

std::vector<KeptFrame> KeepFrames(const std::vector<std::chrono::milliseconds>& delays, std::chrono::milliseconds shortest)
{
    std::vector<KeptFrame> kept;
    for(size_t i = 0; i < delays.size(); i++)
    {
        const std::chrono::milliseconds delay = delays[i] <= FramePacer::kUnset ? FramePacer::kNoSpeed : delays[i];
        if(kept.empty() || kept.back().delay >= shortest)
        {
            kept.push_back({i, delay});
        }
        else
        {
            kept.back().delay += delay;
        }
    }
    return kept;
}

} // namespace aio
