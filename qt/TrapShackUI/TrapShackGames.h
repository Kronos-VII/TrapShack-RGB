/*---------------------------------------------------------*\
| TrapShackGames.h                                          |
|                                                           |
|   A profile for a game: it comes on when the game starts, |
|   and when the game closes everything is as it was. Looks |
|   for them only while a profile has one.                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include "TrapShackGameProfiles.h"

class TrapShackWindow;

class TrapShackGames : public QObject
{
    Q_OBJECT

public:
    explicit TrapShackGames(TrapShackWindow* window);

    /* A program's name as people say it: without .exe */
    static QString  Called(const QString& program);

    QStringList     Of(const QString& profile) const;               /* the programs a profile comes on with */
    QString         On() const;                                     /* the program whose profile is on */
    void            Add(const QString& profile, const QString& program);        /* one that has another profile moves over */
    void            Remove(const QString& program);
    void            Renamed(const QString& profile, const QString& name);
    void            Deleted(const QString& profile);

    /* The user picked a profile, so nothing comes back when the game closes */
    void            UserChose();

    /* These run now */
    void            Look(const std::set<std::string>& running);

signals:
    void            Changed();
    void            Told(QString text);

private:
    void            Tick();
    void            Keep();         /* the list, and what is on */

    TrapShackWindow*                            window;
    TrapShackGameProfiles                       games;
    std::vector<TrapShackGameProfiles::Rule>    rules;
    QVariantMap                                 before;     /* the profile and the startup profile from before the game */
    QTimer                                      timer;
    QElapsedTimer                               started;
};
