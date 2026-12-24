/*---------------------------------------------------------*\
| TrapShackPrograms.h                                       |
|                                                           |
|   The programs that run, by name. Reads Windows' own      |
|   list; no program is opened or touched for it. Empty on  |
|   other systems.                                          |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QHash>
#include <QString>
#include <QVariantList>

namespace TrapShackPrograms
{
    /* Process id -> file name, in lower case */
    QHash<quint32, QString> Running();

    /* The ones with a window: { program, title }, by title. TrapShack and Windows' own are left out */
    QVariantList            Open();
}
