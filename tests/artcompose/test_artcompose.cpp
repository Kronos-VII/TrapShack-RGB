// TrapShack RGB test: a hardware picture is the offline render's layers added up
// in the lighting's colours. Part of the TrapShack RGB project.
// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include "TrapShackArtCompose.h"

using namespace TrapShackArtCompose;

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
    l.cover = { 1.0f };
    for(int z = 0; z < ZONES; z++) l.glow[z] = { 0.0f };
    l.glow[0] = { glow0 };
    l.glow[3] = { glow3 };
    for(int k = 0; k < 2; k++) l.direct[k] = { Direct{ 0, 0, 0.0f } };
    return l;
}

struct Lights { Rgb at[LIGHTS][PLACES]; };
static Lights none;

static void dark_shows_the_base_alone()
{
    Layers l = OnePixel(0.2f, 0.5f, 0.5f);
    Rgb zones[ZONES];
    uint32_t px = 0;
    Compose(l, zones, none.at, &px);
    /* Dark metal under cool light: grey, a breath toward blue */
    CHECK(R(px) > 110 && R(px) < 145); CHECK(R(px) <= G(px)); CHECK(G(px) <= B(px)); CHECK(B(px) - R(px) < 16);
    CHECK((px >> 24) == 255);
    std::printf("PASS dark_shows_the_base_alone\n");
}

static void one_zone_adds_its_light_in_its_colour()
{
    Layers l = OnePixel(0.2f, 0.1f, 0.0f);
    Rgb zones[ZONES];
    uint32_t dark = 0, px = 0;
    Compose(l, zones, none.at, &dark);
    zones[0] = { 1.0f, 0.0f, 0.0f };
    Compose(l, zones, none.at, &px);
    /* Red goes up; green and blue stay as they were */
    CHECK(R(px) > R(dark) + 20); CHECK(G(px) == G(dark)); CHECK(B(px) == B(dark));
    std::printf("PASS one_zone_adds_its_light_in_its_colour\n");
}

static void two_zones_add_up()
{
    Layers two = OnePixel(0.0f, 0.10f, 0.15f), one = OnePixel(0.0f, 0.25f, 0.0f);
    Rgb zones[ZONES];
    zones[0] = { 1.0f, 1.0f, 1.0f };
    zones[3] = { 1.0f, 1.0f, 1.0f };
    uint32_t px = 0, same = 1;
    Compose(two, zones, none.at, &px);
    Compose(one, zones, none.at, &same);
    CHECK(Near(R(px), R(same))); CHECK(R(px) > 100); CHECK(R(px) == G(px)); CHECK(G(px) == B(px));
    std::printf("PASS two_zones_add_up\n");
}

static void too_much_light_levels_off_in_its_own_colour()
{
    Layers l = OnePixel(0.5f, 4.0f, 4.0f);
    Rgb zones[ZONES];
    zones[0] = { 1.0f, 1.0f, 1.0f };
    uint32_t px = 0;
    Compose(l, zones, none.at, &px);
    CHECK(R(px) > 240 && G(px) > 240 && B(px) > 240);
    /* Red does not turn pink, however bright */
    l = OnePixel(0.0f, 4.0f, 4.0f);
    zones[0] = zones[3] = { 1.0f, 0.0f, 0.0f };
    Compose(l, zones, none.at, &px);
    CHECK(R(px) > 250); CHECK(G(px) == 0 && B(px) == 0);
    std::printf("PASS too_much_light_levels_off_in_its_own_colour\n");
}

static void a_light_seen_straight_on_shows_its_own_colour()
{
    Layers l = OnePixel(0.0f, 0.0f, 0.0f);
    l.direct[0] = { Direct{ 2, 5, 1.0f } };
    static Lights lights;
    lights.at[2][5] = { 0.0f, 0.0f, 1.0f };
    Rgb zones[ZONES];
    uint32_t px = 0;
    Compose(l, zones, lights.at, &px);
    /* Blue, and bright enough to read as a light: a little white comes through */
    CHECK(B(px) > 230); CHECK(R(px) > 0); CHECK(R(px) < B(px)); CHECK(R(px) == G(px));
    /* A full red light still reads as red, not pink */
    lights.at[2][5] = { 1.0f, 0.0f, 0.0f };
    Compose(l, zones, lights.at, &px);
    CHECK(R(px) > 230); CHECK(G(px) < 40); CHECK(G(px) == B(px));
    /* A light that is off shows nothing */
    lights.at[2][5] = { 0.0f, 0.0f, 0.0f };
    Compose(l, zones, lights.at, &px);
    CHECK(R(px) == 0 && G(px) == 0 && B(px) == 0);
    std::printf("PASS a_light_seen_straight_on_shows_its_own_colour\n");
}

static void each_quarter_of_a_light_is_a_zone()
{
    CHECK(ZoneOf(0, 0.0) == 0); CHECK(ZoneOf(0, 0.24) == 0);
    CHECK(ZoneOf(0, 0.25) == 1); CHECK(ZoneOf(0, 0.99) == 3);
    CHECK(ZoneOf(1, 0.5) == 6);
    CHECK(ZoneOf(2, 1.0) == ZONES - 1);
    /* Never outside the layers, whatever a picture says */
    CHECK(ZoneOf(200, 3.0) == ZONES - 1); CHECK(ZoneOf(-1, -1.0) == 0);
    std::printf("PASS each_quarter_of_a_light_is_a_zone\n");
}

static void the_page_shows_through_where_the_part_is_not()
{
    Layers l = OnePixel(0.5f, 0.0f, 0.0f);
    Rgb zones[ZONES];
    uint32_t px = 1, whole = 0;
    Compose(l, zones, none.at, &whole);
    l.cover = { 0.0f };
    Compose(l, zones, none.at, &px);
    CHECK(px == 0);
    /* Half covered: half the alpha, and the colour premultiplied by it */
    l.cover = { 0.5f };
    Compose(l, zones, none.at, &px);
    CHECK(Near((int)(px >> 24), 128)); CHECK(Near(R(px), R(whole) / 2)); CHECK(Near(B(px), B(whole) / 2));
    std::printf("PASS the_page_shows_through_where_the_part_is_not\n");
}

static void shrinking_an_edge_keeps_the_parts_own_colour()
{
    /* One covered pixel and one empty: half as much cover, the same light */
    Layers l;
    l.width = 2; l.height = 1;
    l.base = { 0.4f, 0.0f };
    l.cover = { 1.0f, 0.0f };
    for(int z = 0; z < ZONES; z++) l.glow[z] = { 0.2f, 0.0f };
    for(int k = 0; k < 2; k++) l.direct[k] = std::vector<Direct>(2);
    Layers s = Scale(l, 1, 1);
    CHECK(std::abs(s.base[0] - 0.4f) < 1e-5f);
    CHECK(std::abs(s.glow[7][0] - 0.2f) < 1e-5f);
    CHECK(std::abs(s.cover[0] - 0.5f) < 1e-5f);
    std::printf("PASS shrinking_an_edge_keeps_the_parts_own_colour\n");
}

static void shrinking_averages_light_and_keeps_the_two_lights_most_seen()
{
    /* 2 x 2 down to 1 x 1: two pixels show one light, one another, one nothing */
    Layers l;
    l.width = 2; l.height = 2;
    l.base = { 0.0f, 1.0f, 0.0f, 1.0f };
    l.cover = { 1.0f, 1.0f, 1.0f, 1.0f };
    for(int z = 0; z < ZONES; z++) l.glow[z] = { 0.0f, 0.0f, 0.0f, 0.0f };
    l.glow[2] = { 0.2f, 0.2f, 0.6f, 0.6f };
    l.direct[0] = { Direct{ 1, 4, 1.0f }, Direct{ 1, 4, 1.0f }, Direct{ 2, 9, 1.0f }, Direct{ 0, 0, 0.0f } };
    l.direct[1] = std::vector<Direct>(4);

    Layers s = Scale(l, 1, 1);
    CHECK(s.width == 1 && s.height == 1);
    CHECK(s.base.size() == 1 && std::abs(s.base[0] - 0.5f) < 1e-5f);
    CHECK(std::abs(s.glow[2][0] - 0.4f) < 1e-5f);
    CHECK(s.direct[0][0].dev == 1 && s.direct[0][0].place == 4 && std::abs(s.direct[0][0].seen - 0.5f) < 1e-5f);
    CHECK(s.direct[1][0].dev == 2 && s.direct[1][0].place == 9 && std::abs(s.direct[1][0].seen - 0.25f) < 1e-5f);

    /* The same size is the same picture */
    Layers same = Scale(l, 2, 2);
    CHECK(same.base == l.base);
    CHECK(same.direct[0][2].dev == 2 && same.direct[0][2].seen == 1.0f);
    std::printf("PASS shrinking_averages_light_and_keeps_the_two_lights_most_seen\n");
}

static void a_part_that_throws_no_light_keeps_and_adds_none()
{
    Layers zeros;
    zeros.width = 2; zeros.height = 2;
    zeros.base  = { 0.1f, 0.2f, 0.3f, 0.4f };
    zeros.cover = { 1.0f, 0.5f, 1.0f, 0.0f };
    for(int z = 0; z < ZONES; z++) zeros.glow[z] = { 0.0f, 0.0f, 0.0f, 0.0f };
    zeros.direct[0] = { Direct{ 1, 4, 1.0f }, Direct{}, Direct{ 0, 3, 0.5f }, Direct{} };
    zeros.direct[1] = std::vector<Direct>(4);
    zeros.glow[5]   = { 0.1f, 0.0f, 0.2f, 0.0f };

    Layers none = zeros;
    for(int z = 0; z < ZONES; z++) if(z != 5) none.glow[z].clear();

    Rgb zones[ZONES], lights[LIGHTS][PLACES];
    for(Rgb& zone : zones) zone = { 0.9f, 0.4f, 0.1f };
    for(auto& light : lights) for(Rgb& place : light) place = { 0.2f, 0.7f, 0.5f };

    std::vector<uint32_t> with(4), without(4);
    Compose(zeros, zones, lights, with.data());
    Compose(none, zones, lights, without.data());
    CHECK(with == without);

    Layers small = Scale(none, 1, 1);
    CHECK(small.glow[0].empty() && small.glow[11].empty());
    CHECK(small.glow[5] == Scale(zeros, 1, 1).glow[5]);
    std::printf("PASS a_part_that_throws_no_light_keeps_and_adds_none\n");
}

int main()
{
    a_part_that_throws_no_light_keeps_and_adds_none();
    shrinking_averages_light_and_keeps_the_two_lights_most_seen();
    dark_shows_the_base_alone();
    one_zone_adds_its_light_in_its_colour();
    two_zones_add_up();
    too_much_light_levels_off_in_its_own_colour();
    a_light_seen_straight_on_shows_its_own_colour();
    each_quarter_of_a_light_is_a_zone();
    the_page_shows_through_where_the_part_is_not();
    shrinking_an_edge_keeps_the_parts_own_colour();
    if(failures) { std::printf("FAIL %d checks\n", failures); return 1; }
    std::printf("PASS all\n");
    return 0;
}
