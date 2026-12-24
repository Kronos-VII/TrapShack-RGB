/*---------------------------------------------------------*\
| TrapShackDiagnostics.h                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QStringList>
#include <functional>
#include <vector>

class RGBController;

namespace TrapShackDiagnostics
{
    /* A short plain-text report to paste into a message: version, background
       service, fans, coolers and devices. Your Windows user folder is hidden */
    struct Facts
    {
        QString                     version;
        QString                     service;        /* the background service, in words */
        QJsonObject                 fans;           /* fan control's last status */
        QVariantList                coolers;        /* the coolers the service runs */
        std::vector<RGBController*> devices;
    };
    QString Summary(const Facts& facts);

    /* That report, recent logs and settings in one Desktop folder. Its path, or "" */
    QString Collect(const Facts& facts);

    /* Stops other RGB apps' services (asks Windows for permission), then calls done */
    void    TurnOffServices(const QStringList& services, QObject* context, std::function<void()> done);
}
