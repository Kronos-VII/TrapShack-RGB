/*---------------------------------------------------------*\
| TrapShackPrograms.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPrograms.h"

#include <algorithm>

#include <QCoreApplication>
#include <QMap>
#include <QSet>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#endif

namespace TrapShackPrograms
{

#ifdef _WIN32
QHash<quint32, QString> Running()
{
    QHash<quint32, QString> names;
    HANDLE                  snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if(snapshot == INVALID_HANDLE_VALUE)
    {
        return(names);
    }

    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(entry);

    for(BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry))
    {
        names.insert(entry.th32ProcessID, QString::fromWCharArray(entry.szExeFile).toLower());
    }

    CloseHandle(snapshot);
    return(names);
}

/* A window the taskbar would show, and its title */
static BOOL CALLBACK Collect(HWND window, LPARAM to)
{
    wchar_t title[256];

    if(IsWindowVisible(window) && GetWindow(window, GW_OWNER) == NULL && !(GetWindowLongW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)
    && GetWindowTextW(window, title, 256) > 0)
    {
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);

        QMap<quint32, QString>& titles = *reinterpret_cast<QMap<quint32, QString>*>(to);
        if(!titles.contains(process)) titles.insert(process, QString::fromWCharArray(title));
    }
    return(TRUE);
}

QVariantList Open()
{
    static const QSet<QString> WINDOWS_OWN { "explorer.exe", "applicationframehost.exe", "textinputhost.exe", "systemsettings.exe", "shellexperiencehost.exe", "searchhost.exe", "startmenuexperiencehost.exe" };

    QMap<quint32, QString> titles;
    EnumWindows(Collect, reinterpret_cast<LPARAM>(&titles));

    const QHash<quint32, QString> running = Running();
    QSet<QString>                 seen;
    QVariantList                  open;

    for(auto it = titles.constBegin(); it != titles.constEnd(); ++it)
    {
        const QString program = running.value(it.key());

        if(program.isEmpty() || it.key() == (quint32)QCoreApplication::applicationPid() || WINDOWS_OWN.contains(program) || seen.contains(program))
        {
            continue;
        }
        seen.insert(program);
        open.append(QVariantMap { { "program", program }, { "title", it.value() } });
    }

    std::sort(open.begin(), open.end(), [](const QVariant& a, const QVariant& b)
    {
        return(a.toMap().value("title").toString().compare(b.toMap().value("title").toString(), Qt::CaseInsensitive) < 0);
    });
    return(open);
}
#else
QHash<quint32, QString> Running()   { return(QHash<quint32, QString>()); }
QVariantList            Open()      { return(QVariantList()); }
#endif

}
