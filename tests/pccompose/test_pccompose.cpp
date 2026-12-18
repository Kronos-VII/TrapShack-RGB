// TrapShack RGB test: the Home page PC is the offline render's layers added up
// in the lighting's colours. Part of the TrapShack RGB project.
// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include "TrapShackPcCompose.h"

using namespace TrapShackPcCompose;

static int failures = 0;
#define CHECK(cond) do { if(!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); failures++; } } while(0)

static int R(uint32_t p) { return (p >> 16) & 255; }
static int G(uint32_t p) { return (p >> 8) & 255; }
static int B(uint32_t p) { return p & 255; }
static bool Near(int a, int b) { return std::abs(a - b) <= 1; }

/* One pixel, its base light, and two zones that light it */
static Layers OnePixel(float base, float glow0, float glow3)
{
    Layers l;
    l.width = 1; l.height = 1;
    l.base = { base };
    for(int z = 0; z < ZONES; z++) l.glow[z] = { 0.0f };
    l.glow[0] = { glow0 };
    l.glow[3] = { glow3 };
    for(int k = 0; k < 2; k++) l.direct[k] = { Direct{ 0, 0, 0.0f } };
    return l;
}

struct Lights { Rgb at[DEVICES][PLACES]; };
static Lights none;

static void dark_shows_the_base_alone()
{
    Layers l = OnePixel(0.2f, 0.5f, 0.5f);
    Rgb zones[ZONES];
    uint32_t px = 0;
    Compose(l, zones, none.at, &px);
    /* 0.2 linear is 124 in sRGB, and the page's grey has no tint */
    CHECK(Near(R(px), 124)); CHECK(R(px) == G(px)); CHECK(G(px) == B(px));
    CHECK((px >> 24) == 255);
    std::printf("PASS dark_shows_the_base_alone\n");
}

static void one_zone_adds_its_light_in_its_colour()
{
    Layers l = OnePixel(0.2f, 0.3f, 0.0f);
    Rgb zones[ZONES];
    zones[0] = { 1.0f, 0.0f, 0.0f };
    uint32_t px = 0;
    Compose(l, zones, none.at, &px);
    /* red: 0.2 + 0.3 = 0.5 linear, 188; green and blue stay at the base */
    CHECK(Near(R(px), 188)); CHECK(Near(G(px), 124)); CHECK(Near(B(px), 124));
    std::printf("PASS one_zone_adds_its_light_in_its_colour\n");
}

static void two_zones_add_up()
{
    Layers l = OnePixel(0.0f, 0.2f, 0.3f);
    Rgb zones[ZONES];
    zones[0] = { 1.0f, 1.0f, 1.0f };
    zones[3] = { 1.0f, 1.0f, 1.0f };
    uint32_t px = 0;
    Compose(l, zones, none.at, &px);
    CHECK(Near(R(px), 188)); CHECK(Near(G(px), 188)); CHECK(Near(B(px), 188));
    std::printf("PASS two_zones_add_up\n");
}

static void too_much_light_stops_at_white()
{
    Layers l = OnePixel(0.5f, 4.0f, 4.0f);
    Rgb zones[ZONES];
    zones[0] = { 1.0f, 1.0f, 1.0f };
    zones[3] = { 1.0f, 0.0f, 0.0f };
    uint32_t px = 0;
    Compose(l, zones, none.at, &px);
    CHECK(R(px) == 255); CHECK(G(px) == 255); CHECK(B(px) == 255);
    std::printf("PASS too_much_light_stops_at_white\n");
}

static void a_light_seen_straight_on_shows_its_own_colour()
{
    Layers l = OnePixel(0.0f, 0.0f, 0.0f);
    l.direct[0] = { Direct{ 31, 5, 1.0f } };
    static Lights lights;
    lights.at[31][5] = { 0.0f, 0.0f, 1.0f };
    Rgb zones[ZONES];
    uint32_t px = 0;
    Compose(l, zones, lights.at, &px);
    /* Blue, and bright enough to read as a light: a little white comes through */
    CHECK(B(px) == 255); CHECK(R(px) > 0); CHECK(R(px) < B(px)); CHECK(R(px) == G(px));
    /* A full red light still reads as red, not pink */
    lights.at[31][5] = { 1.0f, 0.0f, 0.0f };
    Compose(l, zones, lights.at, &px);
    CHECK(R(px) == 255); CHECK(G(px) < 100); CHECK(G(px) == B(px));
    /* A light that is off shows nothing */
    lights.at[31][5] = { 0.0f, 0.0f, 0.0f };
    Compose(l, zones, lights.at, &px);
    CHECK(R(px) == 0 && G(px) == 0 && B(px) == 0);
    std::printf("PASS a_light_seen_straight_on_shows_its_own_colour\n");
}

static void devices_belong_to_the_zones_the_render_lit()
{
    CHECK(ZoneOf(10) == 0); CHECK(ZoneOf(12) == 0);
    CHECK(ZoneOf(20) == 1); CHECK(ZoneOf(22) == 1);
    CHECK(ZoneOf(30) == 2); CHECK(ZoneOf(32) == 2);
    CHECK(ZoneOf(40) == 3);
    CHECK(ZoneOf(2)  == 4);
    CHECK(ZoneOf(50) == 5); CHECK(ZoneOf(51) == 5);
    CHECK(ZoneOf(4)  == 6);
    CHECK(ZoneOf(5)  == 7); CHECK(ZoneOf(8) == 7);
    std::printf("PASS devices_belong_to_the_zones_the_render_lit\n");
}

static void shrinking_averages_light_and_keeps_the_two_lights_most_seen()
{
    /* 2 x 2 down to 1 x 1: two pixels show a front fan, one a top fan, one nothing */
    Layers l;
    l.width = 2; l.height = 2;
    l.base = { 0.0f, 1.0f, 0.0f, 1.0f };
    for(int z = 0; z < ZONES; z++) l.glow[z] = { 0.0f, 0.0f, 0.0f, 0.0f };
    l.glow[2] = { 0.2f, 0.2f, 0.6f, 0.6f };
    l.direct[0] = { Direct{ 30, 4, 1.0f }, Direct{ 30, 4, 1.0f }, Direct{ 20, 9, 1.0f }, Direct{ 0, 0, 0.0f } };
    l.direct[1] = std::vector<Direct>(4);

    Layers s = Scale(l, 1, 1);
    CHECK(s.width == 1 && s.height == 1);
    CHECK(s.base.size() == 1 && std::abs(s.base[0] - 0.5f) < 1e-5f);
    CHECK(std::abs(s.glow[2][0] - 0.4f) < 1e-5f);
    CHECK(s.direct[0][0].dev == 30 && s.direct[0][0].place == 4 && std::abs(s.direct[0][0].seen - 0.5f) < 1e-5f);
    CHECK(s.direct[1][0].dev == 20 && s.direct[1][0].place == 9 && std::abs(s.direct[1][0].seen - 0.25f) < 1e-5f);

    /* The same size is the same picture */
    Layers same = Scale(l, 2, 2);
    CHECK(same.base == l.base);
    CHECK(same.direct[0][2].dev == 20 && same.direct[0][2].seen == 1.0f);
    std::printf("PASS shrinking_averages_light_and_keeps_the_two_lights_most_seen\n");
}

int main()
{
    shrinking_averages_light_and_keeps_the_two_lights_most_seen();
    dark_shows_the_base_alone();
    one_zone_adds_its_light_in_its_colour();
    two_zones_add_up();
    too_much_light_stops_at_white();
    a_light_seen_straight_on_shows_its_own_colour();
    devices_belong_to_the_zones_the_render_lit();
    if(failures) { std::printf("FAIL %d checks\n", failures); return 1; }
    std::printf("PASS all\n");
    return 0;
}
