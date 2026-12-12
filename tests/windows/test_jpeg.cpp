/*---------------------------------------------------------*\
| test_jpeg.cpp                                             |
|                                                           |
|   The pictures a Turzx screen is sent: what Windows makes |
|   of a frame is a baseline JPEG of the right size, small  |
|   enough, on any thread                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "WindowsJpeg.h"

#include <cstdio>
#include <thread>

static std::vector<uint8_t> Encode(const aio::Frame& frame, int quality)
{
    std::vector<uint8_t> jpeg;
    std::thread([&]() { jpeg = aio::WindowsJpeg(frame, quality); }).join();
    return(jpeg);
}

/* SOF0: a baseline picture, its height and then its width */
static bool IsBaseline(const std::vector<uint8_t>& jpeg, unsigned width, unsigned height)
{
    for(size_t at = 2; at + 9 < jpeg.size() && jpeg[at] == 0xFF;)
    {
        if(jpeg[at + 1] == 0xC0)
        {
            return((unsigned)(jpeg[at + 5] << 8 | jpeg[at + 6]) == height && (unsigned)(jpeg[at + 7] << 8 | jpeg[at + 8]) == width);
        }
        at += 2 + (size_t)(jpeg[at + 2] << 8 | jpeg[at + 3]);
    }
    return(false);
}

int main()
{
    aio::Frame frame(480, 1920);
    for(size_t i = 0; i < frame.rgba.size(); i++)
    {
        frame.rgba[i] = (uint8_t)((i % 4 == 3) ? 255 : (i / 7) ^ (i / 1931));
    }

    const std::vector<uint8_t> fine   = Encode(frame, 90);
    const std::vector<uint8_t> coarse = Encode(frame, 60);

    const bool good = IsBaseline(fine, 480, 1920) && IsBaseline(coarse, 480, 1920) && coarse.size() < fine.size()
                   && coarse.size() <= 1024 * 1024 && Encode(aio::Frame(), 90).empty();

    printf("%s JPEG pictures: %zu bytes at 90, %zu at 60\n", good ? "PASS" : "FAIL", fine.size(), coarse.size());
    return(good ? 0 : 1);
}
