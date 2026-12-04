/*---------------------------------------------------------*\
| TrapShackDiagnostics.h                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>
#include <vector>

class RGBController;

namespace TrapShackDiagnostics
{
    /* Recent logs, settings and a device list in one Desktop folder. Its path, or "" */
    QString Collect(const std::vector<RGBController*>& controllers);

    /* Stops other RGB apps' services (asks Windows for permission), then calls done */
    void    TurnOffServices(const QStringList& services, QObject* context, std::function<void()> done);
}
