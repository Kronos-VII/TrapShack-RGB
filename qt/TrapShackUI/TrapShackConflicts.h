/*---------------------------------------------------------*\
| TrapShackConflicts.h                                      |
|                                                           |
|   Other RGB apps that can fight TrapShack RGB over the    |
|   same lights: which ones are running, what they can      |
|   affect, and which ones the user has chosen to ignore.   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QString>
#include <QStringList>
#include <vector>

namespace TrapShackConflicts
{
    struct App
    {
        QString     id;             /* stable key for the ignore list   */
        QString     name;           /* "ASUS Armoury Crate"             */
        QString     affects;        /* what it can fight over           */
        QString     advice;         /* what to do about it              */
        QStringList services;       /* running Windows services found   */
        QStringList processes;      /* running programs found (exe)     */
        bool        relevant;       /* its brand's devices are in this PC (or it touches everything) */
        bool        ignored;
    };

    /*-----------------------------------------------------*\
    | Running RGB apps (processes and services). Cheap: one |
    | process snapshot and one service list.               |
    \*-----------------------------------------------------*/
    std::vector<App>    Running(const QStringList& vendors);

    /*-----------------------------------------------------*\
    | Ones worth warning about: running, relevant, and not  |
    | ignored                                               |
    \*-----------------------------------------------------*/
    std::vector<App>    Active(const QStringList& vendors);

    bool                IsIgnored(const QString& id);
    void                SetIgnored(const QString& id, bool ignored);
}
