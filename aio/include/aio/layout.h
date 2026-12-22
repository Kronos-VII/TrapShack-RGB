// A screen layout of the user's own: what the service accepts, and how a
// widget snaps into line while it is dragged.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace aio
{

// A layout as JSON, {"back","widgets":[{"kind","style","font","x","y","size","colour","light","text",
// "bold","italic","underline","hidden"}]}. colour is for the words, light for the line, ring or bar.
// x and y are the widget's centre in thousandths of the screen, size its height
// in percent of the screen's shorter side. Returns it with only the known fields,
// or nothing if anything in it is unknown or out of range.
std::optional<std::string> CleanLayout(const std::string& text);

// Whether a face or layout can have this behind it
bool IsBackground(const std::string& name);

// A widget on the screen: its centre and size, in pixels
struct Box
{
    double x = 0;
    double y = 0;
    double w = 0;
    double h = 0;
};

struct Snapped
{
    double                x = 0;
    double                y = 0;
    std::optional<double> guide_x;      // the line it lined up with, if any
    std::optional<double> guide_y;
};

// The nearest place within reach where an edge or the centre of the widget lines
// up with the screen (centre, quarters, margins) or with another widget
Snapped Snap(const Box& moving, const std::vector<Box>& others, double width, double height, double reach);

// One of the nine usual spots: column and row 0, 1 or 2
Box Placed(Box box, int column, int row, double width, double height);

// The gap kept to the edge of the screen
double Margin(double width, double height);

} // namespace aio
