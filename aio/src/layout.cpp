// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/layout.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>

#include "nlohmann/json.hpp"

using json = nlohmann::json;

namespace aio
{

namespace
{
constexpr size_t kMostWidgets  = 24;
constexpr size_t kLongestText  = 80;       // bytes
constexpr int    kSmallest     = 5;        // percent of the shorter side

constexpr std::array<const char*, 14> kKinds{"cpu", "gpu", "cpu_load", "gpu_load", "cpu_temp", "gpu_temp",
                                             "coolant", "pump", "fan", "time", "date", "text", "logo", "wordmark"};
constexpr std::array<const char*, 9>  kStyles{"number", "plain", "ring", "bar", "graph", "card", "level", "row", "meter"};
constexpr std::array<const char*, 10> kBacks{"wave", "silk", "angular", "diagonal", "graphite", "triptych", "pillars", "glow", "colour", "black"};
constexpr std::array<const char*, 3>  kFonts{"modern", "clean", "segoe"};
constexpr std::array<const char*, 4>  kSwitches{"bold", "italic", "underline", "hidden"};

template <size_t N>
bool OneOf(const json& value, const std::array<const char*, N>& known)
{
    return value.is_string() && std::any_of(known.begin(), known.end(), [&](const char* name) { return value == name; });
}

bool Between(const json& value, int low, int high)
{
    return value.is_number_integer() && value >= low && value <= high;
}

bool IsColour(const json& value)
{
    if(!value.is_string())
    {
        return false;
    }
    const std::string text = value.get<std::string>();
    return text.size() == 7 && text[0] == '#' && std::all_of(text.begin() + 1, text.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
}

bool IsText(const json& value)
{
    return value.is_string() && value.get_ref<const std::string&>().size() <= kLongestText;
}

struct Match
{
    double                move = 0;
    std::optional<double> guide;
};

// Along one axis: the smallest move that puts one of the widget's points on a line
void Try(Match& best, double point, double line, double reach)
{
    const double move = line - point;
    if(std::abs(move) <= reach && (!best.guide || std::abs(move) < std::abs(best.move)))
    {
        best = Match{move, line};
    }
}
} // namespace

bool IsBackground(const std::string& name)
{
    return OneOf(json(name), kBacks);
}

std::optional<std::string> CleanLayout(const std::string& text)
{
    const json layout = json::parse(text, nullptr, false);
    if(!layout.is_object() || !layout.contains("widgets") || !layout["widgets"].is_array() || layout["widgets"].size() > kMostWidgets)
    {
        return std::nullopt;
    }
    if(layout.contains("back") && !OneOf(layout["back"], kBacks))
    {
        return std::nullopt;
    }

    json widgets = json::array();
    for(const json& widget : layout["widgets"])
    {
        if(!widget.is_object())
        {
            return std::nullopt;
        }

        const auto has = [&](const char* name) { return widget.contains(name); };
        if(!has("kind") || !OneOf(widget["kind"], kKinds) || !has("x") || !Between(widget["x"], 0, 1000) || !has("y") || !Between(widget["y"], 0, 1000)
           || !has("size") || !Between(widget["size"], kSmallest, 100) || (has("style") && !OneOf(widget["style"], kStyles)) || (has("font") && !OneOf(widget["font"], kFonts))
           || (has("colour") && !IsColour(widget["colour"])) || (has("light") && !IsColour(widget["light"])) || (has("text") && !IsText(widget["text"]))
           || std::any_of(kSwitches.begin(), kSwitches.end(), [&](const char* name) { return has(name) && !widget[name].is_boolean(); }))
        {
            return std::nullopt;
        }

        json kept = json::object();
        for(const char* name : {"kind", "style", "font", "x", "y", "size", "colour", "light", "text", "bold", "italic", "underline", "hidden"})
        {
            if(has(name))
            {
                kept[name] = widget[name];
            }
        }
        widgets.push_back(std::move(kept));
    }
    json clean{{"widgets", std::move(widgets)}};
    if(layout.contains("back"))
    {
        clean["back"] = layout["back"];
    }
    return clean.dump();
}

double Margin(double width, double height)
{
    return std::round(std::min(width, height) * 0.06);
}

Snapped Snap(const Box& moving, const std::vector<Box>& others, double width, double height, double reach)
{
    const double margin = Margin(width, height);
    const double left   = moving.x - moving.w / 2, right  = moving.x + moving.w / 2;
    const double top    = moving.y - moving.h / 2, bottom = moving.y + moving.h / 2;
    Match        x, y;

    // The screen first: on a tie its centre wins
    for(const double part : {0.5, 0.25, 0.75})
    {
        Try(x, moving.x, width * part, reach);
        Try(y, moving.y, height * part, reach);
    }
    Try(x, left, margin, reach);
    Try(x, right, width - margin, reach);
    Try(y, top, margin, reach);
    Try(y, bottom, height - margin, reach);

    for(const Box& other : others)
    {
        Try(x, moving.x, other.x, reach);
        Try(x, left, other.x - other.w / 2, reach);
        Try(x, right, other.x + other.w / 2, reach);
        Try(y, moving.y, other.y, reach);
        Try(y, top, other.y - other.h / 2, reach);
        Try(y, bottom, other.y + other.h / 2, reach);
    }
    return Snapped{moving.x + x.move, moving.y + y.move, x.guide, y.guide};
}

Box Placed(Box box, int column, int row, double width, double height)
{
    const double margin = Margin(width, height);
    const auto   along  = [margin](int at, double size, double length)
    {
        return at <= 0 ? margin + size / 2 : at == 1 ? length / 2 : length - margin - size / 2;
    };
    box.x = along(column, box.w, width);
    box.y = along(row, box.h, height);
    return box;
}

} // namespace aio
