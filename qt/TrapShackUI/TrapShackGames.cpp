/*---------------------------------------------------------*\
| TrapShackGames.cpp                                        |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackGames.h"

#include <algorithm>

#include <QSettings>

#include "TrapShackPrograms.h"
#include "TrapShackTheme.h"
#include "TrapShackWindow.h"

static const int LOOK_EVERY_MS  = 4000;
static const int SETTLED_MS     = 20000;        /* devices and fans are there by then */

TrapShackGames::TrapShackGames(TrapShackWindow* window) : QObject(window), window(window)
{
    for(const QVariant& entry : TrapShackTheme::Settings()->value("games/list").toList())
    {
        const QVariantMap game = entry.toMap();
        rules.push_back({ game.value("program").toString().toStdString(), game.value("profile").toString().toStdString() });
    }

    before = TrapShackTheme::Settings()->value("games/now").toMap();
    if(!before.isEmpty())
    {
        games.Resume(before.value("program").toString().toStdString(), before.value("profile").toString().toStdString());
    }

    started.start();
    timer.setInterval(LOOK_EVERY_MS);
    connect(&timer, &QTimer::timeout, this, &TrapShackGames::Tick);
    if(!rules.empty() || !before.isEmpty()) timer.start();
}

QString TrapShackGames::Called(const QString& program)
{
    return(program.endsWith(".exe") ? program.chopped(4) : program);
}

QStringList TrapShackGames::Of(const QString& profile) const
{
    QStringList programs;
    for(const TrapShackGameProfiles::Rule& rule : rules)
    {
        if(rule.profile == profile.toStdString()) programs << QString::fromStdString(rule.program);
    }
    return(programs);
}

QString TrapShackGames::On() const
{
    return(QString::fromStdString(games.Program()));
}

void TrapShackGames::Add(const QString& profile, const QString& program)
{
    const std::string name = program.trimmed().toLower().toStdString();
    if(name.empty() || profile.isEmpty()) return;

    const auto known = std::find_if(rules.begin(), rules.end(), [&name](const TrapShackGameProfiles::Rule& rule) { return(rule.program == name); });
    if(known != rules.end()) known->profile = profile.toStdString();
    else                     rules.push_back({ name, profile.toStdString() });
    Keep();
}

void TrapShackGames::Remove(const QString& program)
{
    rules.erase(std::remove_if(rules.begin(), rules.end(), [&program](const TrapShackGameProfiles::Rule& rule) { return(rule.program == program.toStdString()); }), rules.end());
    Keep();
}

void TrapShackGames::Renamed(const QString& profile, const QString& name)
{
    for(TrapShackGameProfiles::Rule& rule : rules)
    {
        if(rule.profile == profile.toStdString()) rule.profile = name.toStdString();
    }
    if(before.value("active") == profile)  before["active"]  = name;
    if(before.value("startup") == profile) before["startup"] = name;
    if(games.Profile() == profile.toStdString()) games.Resume(games.Program(), name.toStdString());
    Keep();
}

void TrapShackGames::Deleted(const QString& profile)
{
    rules.erase(std::remove_if(rules.begin(), rules.end(), [&profile](const TrapShackGameProfiles::Rule& rule) { return(rule.profile == profile.toStdString()); }), rules.end());
    Keep();
}

void TrapShackGames::UserChose()
{
    if(games.Program().empty()) return;

    games.UserChose();
    before.clear();
    Keep();
}

void TrapShackGames::Keep()
{
    QVariantList list;
    for(const TrapShackGameProfiles::Rule& rule : rules)
    {
        list.append(QVariantMap { { "program", QString::fromStdString(rule.program) }, { "profile", QString::fromStdString(rule.profile) } });
    }

    if(!before.isEmpty())
    {
        before["program"] = QString::fromStdString(games.Program());
        before["profile"] = QString::fromStdString(games.Profile());
    }
    TrapShackTheme::Settings()->setValue("games/list", list);
    TrapShackTheme::Settings()->setValue("games/now",  before);
    TrapShackTheme::Settings()->sync();

    if(list.isEmpty() && before.isEmpty()) timer.stop();
    else if(!timer.isActive())             timer.start();

    emit Changed();
}

void TrapShackGames::Tick()
{
    if(started.elapsed() < SETTLED_MS || window->IsDetecting() || window->Controllers().empty())
    {
        return;
    }

    std::set<std::string> running;
    for(const QString& program : TrapShackPrograms::Running()) running.insert(program.toStdString());
    Look(running);
}

void TrapShackGames::Look(const std::set<std::string>& running)
{
    const std::string                 was_program = games.Program();
    const std::string                 was_profile = games.Profile();
    const TrapShackGameProfiles::Step step        = games.Look(running, rules);

    if(step.kind == TrapShackGameProfiles::Step::APPLY)
    {
        /* From one game to the next, what was before the first still counts */
        if(before.isEmpty())
        {
            before = window->KeepBeforeGame();
            if(before.isEmpty())
            {
                games.NotYet();
                return;
            }
        }
        window->ApplyForGame(step.profile);
        Keep();
        emit Told(QString("%1 is on while %2 runs").arg(QString::fromStdString(step.profile), Called(On())));
    }
    else if(step.kind == TrapShackGameProfiles::Step::RESTORE)
    {
        if(!before.isEmpty() && !window->RestoreBeforeGame(before))
        {
            games.StillOn(was_program, was_profile);
            return;
        }
        before.clear();
        Keep();
        emit Told(QString("Back to how it was before %1").arg(Called(QString::fromStdString(was_program))));
    }
}
