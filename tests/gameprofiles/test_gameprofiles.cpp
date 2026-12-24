/*---------------------------------------------------------*\
| When a game's profile comes on, and when it goes again    |
\*---------------------------------------------------------*/

#include "TrapShackGameProfiles.h"

#include <cstdio>
#include <string>

using Step  = TrapShackGameProfiles::Step;
using Rules = std::vector<TrapShackGameProfiles::Rule>;

static int failures = 0;

static void Check(const char* what, bool ok)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}

static bool Is(const Step& step, Step::Kind kind, const std::string& profile = "")
{
    return(step.kind == kind && step.profile == profile);
}

int main()
{
    const Rules rules { { "racer.exe", "Race" }, { "space.exe", "Stars" } };

    {
        TrapShackGameProfiles games;
        Check("nothing happens without a game",              Is(games.Look({ "explorer.exe" }, rules), Step::STAY));
        Check("a game's profile comes on",                   Is(games.Look({ "explorer.exe", "racer.exe" }, rules), Step::APPLY, "Race"));
        Check("once",                                        Is(games.Look({ "racer.exe" }, rules), Step::STAY));
        Check("a second game doesn't take over",             Is(games.Look({ "racer.exe", "space.exe" }, rules), Step::STAY));
        Check("a game gone for a moment changes nothing",    Is(games.Look({}, rules), Step::STAY) && Is(games.Look({ "racer.exe" }, rules), Step::STAY));
        Check("nor does the next such moment",               Is(games.Look({}, rules), Step::STAY));
        Check("gone for good, what was before comes back",   Is(games.Look({}, rules), Step::RESTORE));
        Check("once as well",                                Is(games.Look({}, rules), Step::STAY) && games.Program().empty());
    }
    {
        TrapShackGameProfiles games;
        games.Look({ "racer.exe" }, rules);
        games.Look({ "space.exe" }, rules);
        Check("from one game straight to another",           Is(games.Look({ "space.exe" }, rules), Step::APPLY, "Stars"));
        Check("a game taken off the list lets go at once",   Is(games.Look({ "space.exe" }, {}), Step::RESTORE));
    }
    {
        TrapShackGameProfiles games;
        games.Look({ "racer.exe" }, rules);
        Check("another profile for the game that runs",      Is(games.Look({ "racer.exe" }, { { "racer.exe", "Stars" } }), Step::APPLY, "Stars"));
    }
    {
        TrapShackGameProfiles games;
        games.Look({ "racer.exe" }, rules);
        games.UserChose();
        Check("a profile picked by hand stays",              Is(games.Look({ "racer.exe" }, rules), Step::STAY));
        Check("when the game closes too",                    Is(games.Look({}, rules), Step::STAY) && Is(games.Look({}, rules), Step::STAY));
        Check("and the next start counts again",             Is(games.Look({ "racer.exe" }, rules), Step::APPLY, "Race"));
    }
    {
        TrapShackGameProfiles games;
        games.Look({ "racer.exe" }, rules);
        games.NotYet();
        Check("what couldn't be applied is tried again",     Is(games.Look({ "racer.exe" }, rules), Step::APPLY, "Race"));
    }
    {
        TrapShackGameProfiles games;
        games.Resume("racer.exe", "Race");
        Check("TrapShack restarted during a game",           Is(games.Look({ "racer.exe" }, rules), Step::STAY));
        games.Look({}, rules);
        Check("still brings back what was before",           Is(games.Look({}, rules), Step::RESTORE));
        games.StillOn("racer.exe", "Race");
        Check("and tries that again when it couldn't",       Is(games.Look({}, rules), Step::RESTORE));
    }

    std::printf("%d failed\n", failures);
    return(failures == 0 ? 0 : 1);
}
