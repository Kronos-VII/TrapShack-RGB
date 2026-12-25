// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/frame.h"
#include "check.h"

using namespace aio;

namespace
{

Frame Solid(uint16_t width, uint16_t height, uint8_t r, uint8_t g, uint8_t b)
{
    Frame frame(width, height);
    for(size_t i = 0; i < frame.rgba.size(); i += 4)
    {
        frame.rgba[i]     = r;
        frame.rgba[i + 1] = g;
        frame.rgba[i + 2] = b;
        frame.rgba[i + 3] = 255;
    }
    return frame;
}

uint8_t Alpha(const Frame& frame, size_t x, size_t y)
{
    return frame.rgba[(y * frame.width + x) * 4 + 3];
}

const ScreenSpec kRectangle{320, 240, ScreenShape::Rectangle, std::chrono::milliseconds(0)};
const ScreenSpec kCircle{200, 200, ScreenShape::Circle, std::chrono::milliseconds(0)};

// Every pixel its own, transparency too
Frame Mixed(uint16_t width, uint16_t height)
{
    Frame    frame(width, height);
    unsigned value = 7;
    for(uint8_t& byte : frame.rgba)
    {
        value = value * 1103515245u + 12345u;
        byte  = static_cast<uint8_t>(value >> 16);
    }
    return frame;
}

} // namespace

TEST(frame_of_the_panel_size_is_left_as_it_is)
{
    const Frame ready = Mixed(kRectangle.width, kRectangle.height);

    for(const Fit fit : {Fit::Cover, Fit::Contain})
    {
        const auto fitted = FitToScreen(ready, kRectangle, fit);
        CHECK(fitted.has_value());
        CHECK(fitted->rgba == ready.rgba);
    }
}

TEST(frame_dim_and_bgr_are_right_for_every_pixel)
{
    const Frame                ready = Mixed(64, 48);
    const std::vector<uint8_t> bgr   = ToBgr888(ready);
    Frame                      dark  = ready;
    Dim(dark, 37);

    bool right = bgr.size() == size_t(64) * 48 * 3;
    for(size_t i = 0; right && i < size_t(64) * 48; i++)
    {
        for(size_t c = 0; c < 3; c++)
        {
            const unsigned value = ready.rgba[i * 4 + c];
            right = right && bgr[i * 3 + 2 - c] == (value * ready.rgba[i * 4 + 3] + 127) / 255 && dark.rgba[i * 4 + c] == value * 37 / 100;
        }
        right = right && dark.rgba[i * 4 + 3] == ready.rgba[i * 4 + 3];
    }
    CHECK(right);
}

TEST(frame_output_is_exactly_the_panel_size)
{
    const auto fitted = FitToScreen(Solid(1920, 1080, 10, 20, 30), kRectangle, Fit::Cover);

    CHECK(fitted.has_value());
    CHECK(fitted->width == 320 && fitted->height == 240);
    CHECK(fitted->Valid());
}

TEST(frame_cover_fills_every_pixel)
{
    const auto fitted = FitToScreen(Solid(1920, 1080, 10, 20, 30), kRectangle, Fit::Cover);

    CHECK(fitted.has_value());
    CHECK(Alpha(*fitted, 0, 0) == 255);
    CHECK(Alpha(*fitted, 319, 239) == 255);
    CHECK(fitted->rgba[0] == 10 && fitted->rgba[1] == 20 && fitted->rgba[2] == 30);
}

TEST(frame_contain_leaves_transparent_bars)
{
    // A wide picture on a 4:3 panel: bars above and below, picture in the middle
    const auto fitted = FitToScreen(Solid(640, 160, 200, 0, 0), kRectangle, Fit::Contain);

    CHECK(fitted.has_value());
    CHECK(Alpha(*fitted, 160, 0) == 0);
    CHECK(Alpha(*fitted, 160, 239) == 0);
    CHECK(Alpha(*fitted, 160, 120) == 255);
}

TEST(frame_circle_clears_corners_and_keeps_centre)
{
    const auto fitted = FitToScreen(Solid(400, 400, 1, 2, 3), kCircle, Fit::Cover);

    CHECK(fitted.has_value());
    CHECK(Alpha(*fitted, 0, 0) == 0);
    CHECK(Alpha(*fitted, 199, 0) == 0);
    CHECK(Alpha(*fitted, 100, 100) == 255);
}

TEST(frame_big_reduction_averages_detail)
{
    // One-pixel black and white stripes must average to grey, not pick one side
    Frame stripes(640, 480);
    for(size_t y = 0; y < stripes.height; y++)
    {
        for(size_t x = 0; x < stripes.width; x++)
        {
            const uint8_t value = (x % 2 == 0) ? 0 : 255;
            const size_t  at    = (y * stripes.width + x) * 4;
            stripes.rgba[at] = stripes.rgba[at + 1] = stripes.rgba[at + 2] = value;
            stripes.rgba[at + 3] = 255;
        }
    }

    const auto fitted = FitToScreen(stripes, kRectangle, Fit::Cover);

    CHECK(fitted.has_value());
    const uint8_t middle = fitted->rgba[(120 * fitted->width + 160) * 4];
    CHECK(middle > 100 && middle < 155);
}

TEST(bgr_swaps_channels_and_flattens_transparency_onto_black)
{
    Frame frame(2, 1);
    frame.rgba = {1, 2, 3, 255,   200, 100, 50, 0};

    const std::vector<uint8_t> bgr = ToBgr888(frame);

    CHECK(bgr.size() == 6);
    CHECK(bgr[0] == 3 && bgr[1] == 2 && bgr[2] == 1);
    CHECK(bgr[3] == 0 && bgr[4] == 0 && bgr[5] == 0);
    CHECK(ToBgr888(Frame()).empty());
}

TEST(frame_invalid_input_is_rejected)
{
    CHECK(!FitToScreen(Frame(), kRectangle, Fit::Cover).has_value());

    Frame truncated(10, 10);
    truncated.rgba.pop_back();
    CHECK(!FitToScreen(truncated, kRectangle, Fit::Cover).has_value());

    CHECK(!FitToScreen(Solid(10, 10, 0, 0, 0), ScreenSpec{}, Fit::Cover).has_value());
}

namespace
{
// Two pixels side by side: red 10, then red 20
Frame Pair()
{
    Frame pair(2, 1);
    pair.rgba = {10, 0, 0, 255, 20, 0, 0, 255};
    return pair;
}
} // namespace

TEST(frame_turning_is_clockwise)
{
    const Frame quarter = Turned(Pair(), 90);
    CHECK(quarter.width == 1 && quarter.height == 2 && quarter.rgba[0] == 10 && quarter.rgba[4] == 20);

    const Frame half = Turned(Pair(), 180);
    CHECK(half.width == 2 && half.height == 1 && half.rgba[0] == 20 && half.rgba[4] == 10);

    const Frame back = Turned(Pair(), 270);
    CHECK(back.width == 1 && back.height == 2 && back.rgba[0] == 20 && back.rgba[4] == 10);

    CHECK(Turned(Pair(), 0).rgba == Pair().rgba);
    CHECK(Turned(Turned(Pair(), 90), 270).rgba == Pair().rgba);
}

TEST(frame_dimming_keeps_transparency)
{
    Frame pair = Pair();
    Dim(pair, 50);
    CHECK(pair.rgba[0] == 5 && pair.rgba[3] == 255 && pair.rgba[4] == 10);
    Dim(pair, 100);
    CHECK(pair.rgba[4] == 10);
}
