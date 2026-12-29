/*---------------------------------------------------------*\
| TrapShackSmokeTest.h                                      |
|                                                           |
|   Drives the real app end to end for automated testing.   |
|   Enabled only when the TRAPSHACK_SMOKE_TEST environment  |
|   variable names an output folder. It waits for device    |
|   detection, visits every page and dialog, applies every  |
|   effect, colour, profile and the sync engine, saves a    |
|   screenshot of each screen and a report, then exits:     |
|   0 = all good, 1 = a check failed, 2 = timed out.        |
|   A crash ends the process with a non-zero code too.      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QObject>
#include <QElapsedTimer>
#include <QStringList>

class TrapShackWindow;

class TrapShackSmokeTest : public QObject
{
    Q_OBJECT

public:
    static bool             Enabled();
    static void             Start(TrapShackWindow* window);

private:
    explicit TrapShackSmokeTest(TrapShackWindow* window, const QString& folder);

    void                    Run();
    void                    EveryPage(const QString& prefix);   /* a picture of each, named prefix + page */
    void                    EverySize(const QString& list);
    void                    Step(const QString& name, bool ok, const QString& detail = QString());
    void                    Shot(QWidget* widget, const QString& name);
    void                    Settle(int ms);
    QObject*                InterfaceItem(const QString& name, bool hidden = false) const;  /* by its objectName; null when it isn't there, or is hidden and that wasn't asked for */
    QObject*                Needed(const QString& name, bool hidden = false);               /* the same, and not finding it is a failure */
    void                    ScrollDown(const QString& name);
    void                    Record(int ms);
    void                    RecordDemo();
    void                    Finish(int code);

    TrapShackWindow*        window;
    QString                 folder;
    QStringList             report;
    int                     failures    = 0;
    int                     demo_frame  = 0;
    QStringList             demo_timing;
    QElapsedTimer           demo_clock;
    qint64                  demo_last   = 0;
};
