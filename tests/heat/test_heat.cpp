// TrapShack RGB test: how warm is good, warm and hot, and the colour each temperature gets.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdio>
#include <string>
#include "TrapShackHeat.h"

using namespace TrapShackHeat;

static int fails = 0;
static void expect(bool ok, const char* what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); if(!ok) fails++; }
static bool same(Colour a, Colour b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

int main()
{
    for(const char* kind : { "cpu", "gpu", "liquid", "vrm", "hotspot", "vram", "drive", "board" })
    {
        const Scale* scale = Of(kind);
        expect(scale != nullptr && scale->good < scale->warm && scale->warm < scale->hot, kind);
        if(scale == nullptr) continue;

        expect(same(Paint(*scale, 20), GOOD) && same(Paint(*scale, scale->good), GOOD), "  cool is green");
        expect(same(Paint(*scale, scale->warm), WARM), "  warm is amber");
        expect(same(Paint(*scale, scale->hot), HOT) && same(Paint(*scale, 150), HOT), "  hot is red, and stays red");
        expect(std::string(Word(*scale, scale->warm - 1)) == "Good" && std::string(Word(*scale, scale->warm)) == "Warm"
            && std::string(Word(*scale, scale->hot - 1)) == "Warm" && std::string(Word(*scale, scale->hot)) == "Hot", "  and it says so in words");

        bool redder = true, smooth = true;
        for(double t = 20; t < 120; t += 0.5)
        {
            const Colour a = Paint(*scale, t), b = Paint(*scale, t + 0.5);
            redder = redder && b.r >= a.r && b.g <= a.g;
            smooth = smooth && b.r - a.r <= 30 && a.g - b.g <= 30;
        }
        expect(redder, "  never greener as it gets hotter");
        expect(smooth, "  no jumps on the way");

        expect(same(Calm(*scale, 20), PLAIN) && same(Calm(*scale, scale->good), PLAIN), "  in the app's windows a normal one is white");
        bool alike = true, steady = true;
        for(double t = 20; t < 120; t += 0.5)
        {
            const Colour a = Calm(*scale, t), b = Calm(*scale, t + 0.5);
            alike  = alike && (t < scale->warm || same(a, Paint(*scale, t)));
            steady = steady && b.b <= a.b + 1 && a.g - b.g <= 30;
        }
        expect(alike, "  and from warm on it is the same as everywhere");
        expect(steady, "  with no jumps on the way there");
    }
    expect(Of("liquid")->hot < Of("cpu")->good, "liquid is judged by its own scale");
    expect(Of("pump") == nullptr && Of("cpuLoad") == nullptr && Of("") == nullptr, "speeds and loads have no temperature colour");
    printf("%s\n", fails ? "FAILED" : "all heat checks passed");
    return fails;
}
