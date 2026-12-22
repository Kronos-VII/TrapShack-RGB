/*---------------------------------------------------------*\
| TrapShackFanClient.h                                      |
|                                                           |
|   Talks to TrapShack Fan Control (run by the background   |
|   service) over its local pipe, on a worker thread so the |
|   window never waits on it.                               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

class TrapShackFanClient : public QObject
{
    Q_OBJECT

public:
    explicit TrapShackFanClient(QObject* parent = nullptr);
    ~TrapShackFanClient();

    /*-----------------------------------------------------*\
    | Queue a command. Replies arrive as Reply(); a missing |
    | engine arrives as Unreachable().                      |
    \*-----------------------------------------------------*/
    void            Send(const QJsonObject& command);
    void            RequestStatus();

    /*-----------------------------------------------------*\
    | How the fans are once every command queued before     |
    | this has run. Always answered, by CaughtUp(): empty   |
    | when the engine is missing                            |
    \*-----------------------------------------------------*/
    void            CatchUp();

signals:
    void            Reply(QJsonObject reply);
    void            Unreachable();
    void            CaughtUp(QJsonObject status);

private:
    void            Run();

    std::mutex              mutex;
    std::condition_variable cv;
    std::deque<QByteArray>  queue;
    bool                    quitting    = false;
    bool                    status_queued = false;
    std::thread             worker;
};
