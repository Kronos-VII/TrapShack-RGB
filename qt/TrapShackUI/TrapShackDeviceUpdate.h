/*---------------------------------------------------------*\
| TrapShackDeviceUpdate.h                                   |
|                                                           |
|   Guides you through a maker's own firmware update tool,  |
|   or through its app, open just for the update.           |
|   TrapShack never writes firmware itself.                 |
|                                                           |
|   While the tool writes to a controller nothing else may  |
|   talk to it, so the guide is a program of its own: the   |
|   app closes, the background service is stopped (it hands |
|   the fans back first), and until the update is over      |
|   opening the app brings up the guide instead.            |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>
#include <functional>
#include <vector>
#include "TrapShackFirmware.h"

class QCheckBox;
class QLabel;
class QPushButton;
class QTimer;

namespace TrapShackDeviceUpdate
{
    struct Session
    {
        TrapShackFirmware::Hub  hub;                /* the device as it was */
        bool                    service = false;    /* the background service was running */
        TrapShackFirmware::Route route  = TrapShackFirmware::ROUTE_TOOL;
    };

    /*-----------------------------------------------------*\
    | Kept on disk, so a crash or a restart in the middle   |
    | is known the next time                                |
    \*-----------------------------------------------------*/
    bool    Save(const Session& session);

    /* An update was begun and nothing has the devices since */
    bool    Waiting();

    /* The guide. old_pid: the app that is closing; 0: carry on with one that was begun */
    int     Run(int argc, char* argv[], unsigned long old_pid);
}

class TrapShackDeviceUpdateDialog : public QDialog
{
    Q_OBJECT

public:
    struct Actions
    {
        std::function<QString()>                                let_go;         /* off the interface thread; what went wrong, or empty */
        std::function<bool()>                                   hands_off;      /* still nothing of TrapShack has the devices */
        std::function<bool()>                                   still_open;     /* the maker's app */
        std::function<void(const QString&)>                     open_page;
        std::function<std::vector<TrapShackFirmware::Hub>()>    read;           /* off the interface thread */
        std::function<void()>                                   reopen;
    };

    TrapShackDeviceUpdateDialog(const TrapShackDeviceUpdate::Session& session, const Actions& actions, QWidget* parent = nullptr);

    void                        LetGo();
    void                        Guide();
    void                        Finish();

    /* Closing it is the same as finishing, so it asks first */
    void                        reject() override;

protected:
    bool                        nativeEvent(const QByteArray& type, void* message, qintptr* result) override;

private:
    enum State { STATE_LETTING_GO, STATE_REFUSED, STATE_GUIDE, STATE_READING, STATE_DONE };

    void                        Show(State state, const QString& headline, const QString& text);
    void                        Watch();
    void                        Reopen();
    bool                        SureNothingRuns();
    void                        Result(const std::vector<TrapShackFirmware::Hub>& now);

    TrapShackFirmware::Hub      hub;
    TrapShackFirmware::Route    route;
    Actions                     actions;
    State                       state = STATE_LETTING_GO;

    QLabel*                     headline;
    QLabel*                     text;
    QWidget*                    steps;
    QLabel*                     warning;
    QCheckBox*                  finished;
    QPushButton*                page;
    QPushButton*                back;
    QPushButton*                next;
    QTimer*                     watch;
};
