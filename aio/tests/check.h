// A deliberately tiny test harness: no dependencies to install or update.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <vector>

namespace test
{

struct Case
{
    const char* name;
    void      (*run)();
};

std::vector<Case>& Cases();
void               Fail(const char* expression, const char* file, int line);

struct Register
{
    Register(const char* name, void (*run)()) { Cases().push_back({name, run}); }
};

} // namespace test

#define TEST(name)                                  \
    static void name();                             \
    static test::Register register_##name(#name, name); \
    static void name()

#define CHECK(condition)                            \
    do                                              \
    {                                               \
        if(!(condition))                            \
        {                                           \
            test::Fail(#condition, __FILE__, __LINE__); \
        }                                           \
    } while(0)
