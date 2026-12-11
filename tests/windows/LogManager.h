// Stands in for the app's log: the Windows tests print instead.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdio>

#define LOG_WARNING(...) (std::printf(__VA_ARGS__), std::printf("\n"))
#define LOG_ERROR(...)   (std::printf(__VA_ARGS__), std::printf("\n"))
