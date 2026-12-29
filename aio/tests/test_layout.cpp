// The user's own screen layouts: what is accepted, and snapping into line.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/layout.h"
#include "check.h"
#include "nlohmann/json.hpp"

using namespace aio;
using json = nlohmann::json;

namespace
{
json Widget()
{
    return json{{"kind", "gpu_load"}, {"style", "number"}, {"x", 250}, {"y", 500}, {"size", 60}};
}

std::string With(const char* name, const json& value)
{
    json widget  = Widget();
    widget[name] = value;
    return json{{"widgets", {widget}}}.dump();
}
} // namespace

TEST(layout_keeps_what_it_knows_and_drops_the_rest)
{
    const auto clean = CleanLayout(json{{"widgets", {Widget()}}, {"extra", 1}}.dump());
    CHECK(clean && json::parse(*clean) == json({{"widgets", {Widget()}}}));

    json widget      = Widget();
    widget["path"]   = "C:/secret";
    widget["colour"] = "#12abEF";
    const auto kept  = CleanLayout(json{{"widgets", {widget}}}.dump());
    CHECK(kept && json::parse(*kept)["widgets"][0].value("colour", "") == "#12abEF");
    CHECK(kept && !json::parse(*kept)["widgets"][0].contains("path"));

    const auto empty = CleanLayout(R"({"widgets":[]})");
    CHECK(empty && json::parse(*empty)["widgets"].empty());
}

TEST(layout_refuses_anything_odd)
{
    CHECK(!CleanLayout(""));
    CHECK(!CleanLayout("[]"));
    CHECK(!CleanLayout("{}"));
    CHECK(!CleanLayout(R"({"widgets":[7]})"));
    CHECK(!CleanLayout(With("kind", "rm")));
    CHECK(!CleanLayout(With("kind", 4)));
    CHECK(!CleanLayout(With("style", "comic")));
    CHECK(!CleanLayout(With("x", -1)));
    CHECK(!CleanLayout(With("x", 1001)));
    CHECK(!CleanLayout(With("y", "500")));
    CHECK(!CleanLayout(With("size", 4)));
    CHECK(!CleanLayout(With("size", 101)));
    CHECK(!CleanLayout(With("colour", "red")));
    CHECK(!CleanLayout(With("text", std::string(81, 'a'))));
    CHECK(CleanLayout(With("text", "My PC")));
    CHECK(CleanLayout(With("kind", "logo")));

    json many = json::array();
    for(int i = 0; i < 25; i++)
    {
        many.push_back(Widget());
    }
    CHECK(!CleanLayout(json{{"widgets", many}}.dump()));
}

TEST(snap_to_the_middle_of_the_screen)
{
    const Snapped s = Snap(Box{955, 246, 200, 100}, {}, 1920, 480, 14);
    CHECK(s.x == 960 && s.y == 240);
    CHECK(s.guide_x && *s.guide_x == 960 && s.guide_y && *s.guide_y == 240);
}

TEST(snap_leaves_a_widget_alone_out_of_reach)
{
    const Snapped s = Snap(Box{700, 180, 200, 100}, {}, 1920, 480, 14);
    CHECK(s.x == 700 && s.y == 180 && !s.guide_x && !s.guide_y);
}

TEST(snap_lines_up_edges_with_another_widget)
{
    const Box other{1300, 150, 500, 120};                           // left 1050, right 1550

    const Snapped left = Snap(Box{1254, 330, 400, 120}, {other}, 1920, 480, 14);
    CHECK(left.x == 1250 && left.guide_x && *left.guide_x == 1050);

    const Snapped right = Snap(Box{1346, 330, 400, 120}, {other}, 1920, 480, 14);
    CHECK(right.x == 1350 && right.guide_x && *right.guide_x == 1550);

    const Snapped level = Snap(Box{600, 156, 300, 200}, {other}, 1920, 480, 14);
    CHECK(level.y == 150 && level.guide_y && *level.guide_y == 150);
}

TEST(snap_keeps_to_the_margin)
{
    const double margin = Margin(1920, 480);
    const Snapped s     = Snap(Box{margin + 105, margin + 44, 200, 100}, {}, 1920, 480, 14);
    CHECK(s.x == margin + 100 && s.y == margin + 50);
}

TEST(the_nine_usual_spots)
{
    const double margin = Margin(1920, 480);
    const Box    box{1, 2, 200, 100};

    const Box corner = Placed(box, 0, 0, 1920, 480);
    CHECK(corner.x == margin + 100 && corner.y == margin + 50 && corner.w == 200);

    const Box middle = Placed(box, 1, 1, 1920, 480);
    CHECK(middle.x == 960 && middle.y == 240);

    const Box end = Placed(box, 2, 2, 1920, 480);
    CHECK(end.x == 1920 - margin - 100 && end.y == 480 - margin - 50);
}

TEST(layout_styles_backgrounds_and_fonts_are_checked)
{
    const std::string bar = R"({"kind":"gpu_load","style":"bar","x":500,"y":500,"size":30,"text":"RTX","font":"clean"})";

    const auto kept = CleanLayout(R"({"back":"black","widgets":[)" + bar + "]}");
    CHECK(kept && kept->find("\"back\":\"black\"") != std::string::npos && kept->find("\"font\":\"clean\"") != std::string::npos && kept->find("\"bar\"") != std::string::npos);
    CHECK(!CleanLayout(R"({"back":"pink","widgets":[]})"));
    CHECK(CleanLayout(R"({"back":"wave","widgets":[]})").has_value());
    CHECK(IsBackground("wave") && IsBackground("black") && !IsBackground("pink"));
    CHECK(!CleanLayout(R"({"widgets":[{"kind":"time","x":1,"y":1,"size":30,"font":7}]})"));
}

TEST(layout_keeps_how_words_look_and_what_is_hidden)
{
    for(const char* name : {"bold", "italic", "underline", "hidden"})
    {
        const auto kept = CleanLayout(With(name, true));
        CHECK(kept && json::parse(*kept)["widgets"][0].value(name, false));
        CHECK(!CleanLayout(With(name, 1)));
        CHECK(!CleanLayout(With(name, "yes")));
    }
    const auto light = CleanLayout(With("light", "#FF0010"));
    CHECK(light && json::parse(*light)["widgets"][0].value("light", "") == "#FF0010");
    CHECK(!CleanLayout(With("light", "bright")));
}

TEST(layout_knows_graphs_the_wordmark_and_every_background)
{
    CHECK(CleanLayout(With("kind", "wordmark")));
    CHECK(CleanLayout(With("style", "graph")));
    CHECK(CleanLayout(With("style", "card")));
    CHECK(CleanLayout(With("style", "level")));
    CHECK(CleanLayout(With("style", "row")));
    CHECK(CleanLayout(With("style", "meter")));
    CHECK(CleanLayout(With("font", "segoe")));
    for(const char* back : {"silk", "angular", "diagonal", "graphite", "triptych", "pillars"})
    {
        CHECK(IsBackground(back));
    }
}
