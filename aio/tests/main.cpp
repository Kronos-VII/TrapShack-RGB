// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdio>

#include "check.h"

namespace test
{

namespace
{
int failures = 0;
}

std::vector<Case>& Cases()
{
    static std::vector<Case> cases;
    return cases;
}

void Fail(const char* expression, const char* file, int line)
{
    std::printf("  FAILED %s:%d  %s\n", file, line, expression);
    failures++;
}

} // namespace test

int main()
{
    for(const test::Case& c : test::Cases())
    {
        std::printf("%s\n", c.name);
        c.run();
    }

    std::printf("%zu tests, %d failed checks\n", test::Cases().size(), test::failures);
    return test::failures == 0 ? 0 : 1;
}
