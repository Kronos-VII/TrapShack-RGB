// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/frame.h"

#include <algorithm>
#include <array>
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

// Where one row or column of the panel comes from in the picture: between two
// of its pixels, and how far along. Worked out once for each, not per pixel
struct Place
{
    size_t first  = 0;
    size_t second = 0;
    double along  = 0.0;
    bool   inside = false;      // outside the picture in Contain mode: stays transparent
};

std::vector<Place> Places(size_t count, size_t length, double start, double drawn, double scale)
{
    std::vector<Place> places(count);
    for(size_t i = 0; i < count; i++)
    {
        const double at     = i + 0.5;
        const double source = std::clamp((at - start) / scale - 0.5, 0.0, static_cast<double>(length - 1));

        places[i].first  = static_cast<size_t>(source);
        places[i].second = std::min(places[i].first + 1, length - 1);
        places[i].along  = source - static_cast<double>(places[i].first);
        places[i].inside = at >= start && at <= start + drawn;
    }
    return places;
}

Frame Scaled(const Frame& source, const ScreenSpec& screen, Fit fit)
{
    const double             scale   = ScaleFor(source, screen, fit);
    const double             drawn_w = source.width * scale;
    const double             drawn_h = source.height * scale;
    const std::vector<Place> columns = Places(screen.width, source.width, (screen.width - drawn_w) / 2.0, drawn_w, scale);
    const std::vector<Place> rows    = Places(screen.height, source.height, (screen.height - drawn_h) / 2.0, drawn_h, scale);

    Frame    out(screen.width, screen.height);
    uint8_t* pixel = out.rgba.data();

    for(const Place& row : rows)
    {
        const uint8_t* above = &source.rgba[Index(source, 0, row.first)];
        const uint8_t* below = &source.rgba[Index(source, 0, row.second)];

        for(const Place& column : columns)
        {
            const size_t left  = column.first * kChannels;
            const size_t right = column.second * kChannels;

            for(size_t c = 0; row.inside && column.inside && c < kChannels; c++)
            {
                const double top    = above[left + c] * (1.0 - column.along) + above[right + c] * column.along;
                const double bottom = below[left + c] * (1.0 - column.along) + below[right + c] * column.along;
                pixel[c]            = static_cast<uint8_t>(top * (1.0 - row.along) + bottom * row.along + 0.5);
            }
            pixel += kChannels;
        }
    }
    return out;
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

    Frame out = source;     // already the size of the panel, as what the app and the player make is
    if(source.width != screen.width || source.height != screen.height)
    {
        while(ScaleFor(out, screen, fit) <= 0.5 && out.width >= 2 && out.height >= 2)
        {
            out = Halve(out);
        }
        out = Scaled(out, screen, fit);
    }

    if(screen.shape == ScreenShape::Circle)
    {
        ApplyCircleMask(out);
    }

    return out;
}

Frame Turned(const Frame& source, unsigned degrees)
{
    if(!source.Valid() || (degrees != 90 && degrees != 180 && degrees != 270))
    {
        return source;
    }

    const bool sideways = degrees != 180;
    Frame      out(sideways ? source.height : source.width, sideways ? source.width : source.height);

    for(size_t y = 0; y < source.height; y++)
    {
        for(size_t x = 0; x < source.width; x++)
        {
            const size_t right = source.width - 1 - x;
            const size_t below = source.height - 1 - y;
            const size_t to    = degrees == 90  ? Index(out, below, x)
                               : degrees == 180 ? Index(out, right, below)
                                                : Index(out, y, right);
            std::copy_n(&source.rgba[Index(source, x, y)], kChannels, &out.rgba[to]);
        }
    }
    return out;
}

void Dim(Frame& frame, unsigned percent)
{
    if(percent >= 100)
    {
        return;
    }

    std::array<uint8_t, 256> dimmed;
    for(size_t value = 0; value < dimmed.size(); value++)
    {
        dimmed[value] = static_cast<uint8_t>(value * percent / 100);
    }

    for(size_t i = 0; i < frame.rgba.size(); i += kChannels)
    {
        for(size_t c = 0; c < 3; c++)
        {
            frame.rgba[i + c] = dimmed[frame.rgba[i + c]];
        }
    }
}

std::vector<uint8_t> ToBgr888(const Frame& frame)
{
    std::vector<uint8_t> bgr;
    if(!frame.Valid())
    {
        return bgr;
    }

    bgr.resize(static_cast<size_t>(frame.width) * frame.height * 3);

    uint8_t* to = bgr.data();
    for(const uint8_t *from = frame.rgba.data(), *end = from + frame.rgba.size(); from != end; from += kChannels, to += 3)
    {
        const unsigned alpha = from[3];
        const auto     flat  = [alpha](unsigned value) { return static_cast<uint8_t>(alpha == 255 ? value : (value * alpha + 127) / 255); };

        to[0] = flat(from[2]);
        to[1] = flat(from[1]);
        to[2] = flat(from[0]);
    }

    return bgr;
}

} // namespace aio
