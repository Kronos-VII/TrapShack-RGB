// An RGBA image and the one operation every screen needs: fit it to the
// panel's exact size and shape.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "aio/types.h"

namespace aio
{

struct Frame
{
    uint16_t             width  = 0;
    uint16_t             height = 0;
    std::vector<uint8_t> rgba;  // width * height * 4, row by row, not premultiplied

    Frame() = default;
    Frame(uint16_t w, uint16_t h) : width(w), height(h), rgba(static_cast<size_t>(w) * h * 4, 0) {}

    bool Valid() const { return width > 0 && height > 0 && rgba.size() == static_cast<size_t>(width) * height * 4; }
};

enum class Fit
{
    Cover,   // fill the panel, cropping the overflow
    Contain  // show everything, leaving transparent bars
};

// Returns an image exactly the size of the panel. Round panels get a softly
// anti-aliased circular edge. Nothing if the source image is invalid.
std::optional<Frame> FitToScreen(const Frame& source, const ScreenSpec& screen, Fit fit);

// Turned clockwise by 90, 180 or 270 degrees; anything else leaves it as it is
Frame Turned(const Frame& source, unsigned degrees);

// Down to a share of its brightness, 0 to 100
void  Dim(Frame& frame, unsigned percent);

// Packed blue, green, red bytes with transparency flattened onto black.
// Empty if the frame is invalid.
std::vector<uint8_t> ToBgr888(const Frame& frame);

} // namespace aio
