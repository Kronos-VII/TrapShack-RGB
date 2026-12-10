// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/frame.h"

#include <algorithm>
#include <cmath>

namespace aio
{
namespace
{

constexpr size_t kChannels = 4;

size_t Index(const Frame& frame, size_t x, size_t y)
{
    return (y * frame.width + x) * kChannels;
}

// Averages each 2x2 block. Used before a big reduction so fine detail is
// averaged instead of skipped, which would shimmer on a small panel.
Frame Halve(const Frame& source)
{
    Frame half(static_cast<uint16_t>(source.width / 2), static_cast<uint16_t>(source.height / 2));

    for(size_t y = 0; y < half.height; y++)
    {
        for(size_t x = 0; x < half.width; x++)
        {
            for(size_t c = 0; c < kChannels; c++)
            {
                const unsigned sum = source.rgba[Index(source, 2 * x, 2 * y) + c]
                                   + source.rgba[Index(source, 2 * x + 1, 2 * y) + c]
                                   + source.rgba[Index(source, 2 * x, 2 * y + 1) + c]
                                   + source.rgba[Index(source, 2 * x + 1, 2 * y + 1) + c];
                half.rgba[Index(half, x, y) + c] = static_cast<uint8_t>((sum + 2) / 4);
            }
        }
    }

    return half;
}

double ScaleFor(const Frame& source, const ScreenSpec& screen, Fit fit)
{
    const double sx = static_cast<double>(screen.width) / source.width;
    const double sy = static_cast<double>(screen.height) / source.height;
    return fit == Fit::Cover ? std::max(sx, sy) : std::min(sx, sy);
}

void SampleBilinear(const Frame& source, double u, double v, uint8_t* out)
{
    u = std::clamp(u, 0.0, static_cast<double>(source.width - 1));
    v = std::clamp(v, 0.0, static_cast<double>(source.height - 1));

    const size_t x0 = static_cast<size_t>(u);
    const size_t y0 = static_cast<size_t>(v);
    const size_t x1 = std::min<size_t>(x0 + 1, source.width - 1);
    const size_t y1 = std::min<size_t>(y0 + 1, source.height - 1);
    const double fx = u - static_cast<double>(x0);
    const double fy = v - static_cast<double>(y0);

    for(size_t c = 0; c < kChannels; c++)
    {
        const double top    = source.rgba[Index(source, x0, y0) + c] * (1.0 - fx) + source.rgba[Index(source, x1, y0) + c] * fx;
        const double bottom = source.rgba[Index(source, x0, y1) + c] * (1.0 - fx) + source.rgba[Index(source, x1, y1) + c] * fx;
        out[c] = static_cast<uint8_t>(top * (1.0 - fy) + bottom * fy + 0.5);
    }
}

void ApplyCircleMask(Frame& frame)
{
    const double radius = std::min(frame.width, frame.height) / 2.0;
    const double cx     = frame.width / 2.0;
    const double cy     = frame.height / 2.0;

    for(size_t y = 0; y < frame.height; y++)
    {
        for(size_t x = 0; x < frame.width; x++)
        {
            const double distance = std::hypot(x + 0.5 - cx, y + 0.5 - cy);
            const double coverage = std::clamp(radius - distance + 0.5, 0.0, 1.0);
            uint8_t&     alpha    = frame.rgba[Index(frame, x, y) + 3];
            alpha                 = static_cast<uint8_t>(alpha * coverage + 0.5);
        }
    }
}

} // namespace

std::optional<Frame> FitToScreen(const Frame& source, const ScreenSpec& screen, Fit fit)
{
    if(!source.Valid() || screen.width == 0 || screen.height == 0)
    {
        return std::nullopt;
    }

    Frame work = source;
    while(ScaleFor(work, screen, fit) <= 0.5 && work.width >= 2 && work.height >= 2)
    {
        work = Halve(work);
    }

    const double scale  = ScaleFor(work, screen, fit);
    const double drawn_w = work.width * scale;
    const double drawn_h = work.height * scale;
    const double left   = (screen.width - drawn_w) / 2.0;
    const double top    = (screen.height - drawn_h) / 2.0;

    Frame out(screen.width, screen.height);

    for(size_t y = 0; y < out.height; y++)
    {
        for(size_t x = 0; x < out.width; x++)
        {
            const double px = x + 0.5;
            const double py = y + 0.5;

            if(px < left || px > left + drawn_w || py < top || py > top + drawn_h)
            {
                continue;   // outside the picture in Contain mode: stays transparent
            }

            SampleBilinear(work, (px - left) / scale - 0.5, (py - top) / scale - 0.5, &out.rgba[Index(out, x, y)]);
        }
    }

    if(screen.shape == ScreenShape::Circle)
    {
        ApplyCircleMask(out);
    }

    return out;
}

std::vector<uint8_t> ToBgr888(const Frame& frame)
{
    std::vector<uint8_t> bgr;
    if(!frame.Valid())
    {
        return bgr;
    }

    bgr.reserve(static_cast<size_t>(frame.width) * frame.height * 3);
    for(size_t i = 0; i < frame.rgba.size(); i += kChannels)
    {
        const unsigned alpha = frame.rgba[i + 3];
        for(size_t c = 3; c-- > 0;)     // blue, green, red
        {
            bgr.push_back(static_cast<uint8_t>((frame.rgba[i + c] * alpha + 127) / 255));
        }
    }

    return bgr;
}

} // namespace aio
