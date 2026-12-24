/*---------------------------------------------------------*\
| TrapShackUpdater.h                                        |
|                                                           |
|   Automatic updates from the project's GitHub releases.   |
|   Uses WinHTTP, so the app needs no extra libraries.      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QString>
#include <functional>

namespace TrapShackUpdater
{
    struct Release
    {
        QString     version;        /* "2026.11.28.1712"            */
        QString     url;            /* the installer's download     */
        qint64      size = 0;       /* bytes, to check the download */
        QString     digest;         /* "sha256:...", GitHub's own   */
        QString     notes;
    };

    /*-----------------------------------------------------*\
    | This build's version, stamped by the build script     |
    \*-----------------------------------------------------*/
    QString     CurrentVersion();

    /*-----------------------------------------------------*\
    | True when a is newer than b ("1.2.10" > "1.2.9")      |
    \*-----------------------------------------------------*/
    bool        IsNewer(const QString& a, const QString& b);

    /*-----------------------------------------------------*\
    | A file is exactly the one with this "sha256:..."      |
    \*-----------------------------------------------------*/
    bool        Matches(const QString& path, const QString& digest);

    /*-----------------------------------------------------*\
    | Blocking: run off the interface thread               |
    \*-----------------------------------------------------*/
    bool        FetchLatest(Release& release, QString& error);
    bool        Download(const Release& release, const QString& path, std::function<void(int)> progress, QString& error);

    /*-----------------------------------------------------*\
    | Starts the installer quietly; it closes this app,     |
    | updates everything and opens the new version          |
    \*-----------------------------------------------------*/
    bool        RunInstaller(const QString& path);
}
