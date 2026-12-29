/*---------------------------------------------------------*\
| TrapShackFanClient.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFanClient.h"
#include "TrapShackSmokeTest.h"

#include <QJsonDocument>
#include <QMetaObject>

#ifdef _WIN32
#include "TrapShackFanHost.h"
#endif

static const QByteArray STATUS_REQUEST   = QByteArray("{\"cmd\":\"status\"}");
static const QByteArray CATCH_UP_REQUEST = QByteArray("{ \"cmd\": \"status\" }");       /* the same to the engine, told apart here */

TrapShackFanClient::TrapShackFanClient(QObject* parent) : QObject(parent)
{
    worker = std::thread(&TrapShackFanClient::Run, this);
}

TrapShackFanClient::~TrapShackFanClient()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        quitting = true;
    }

    cv.notify_all();

    if(worker.joinable())
    {
        worker.join();
    }
}

void TrapShackFanClient::Send(const QJsonObject& command)
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        queue.push_back(QJsonDocument(command).toJson(QJsonDocument::Compact));
    }

    cv.notify_all();
}

void TrapShackFanClient::RequestStatus()
{
    {
        std::lock_guard<std::mutex> lock(mutex);

        /*-------------------------------------------------*\
        | Never pile up status polls behind a slow reply    |
        \*-------------------------------------------------*/
        if(status_queued)
        {
            return;
        }

        status_queued = true;
        queue.push_back(STATUS_REQUEST);
    }

    cv.notify_all();
}

void TrapShackFanClient::CatchUp()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        queue.push_back(CATCH_UP_REQUEST);
    }

    cv.notify_all();
}

void TrapShackFanClient::Run()
{
    while(true)
    {
        QByteArray request;

        {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait(lock, [this]() { return(quitting || !queue.empty()); });

            if(quitting)
            {
                return;
            }

            request = queue.front();
            queue.pop_front();

            if(request == STATUS_REQUEST)
            {
                status_queued = false;
            }
        }

        std::string answer;

#ifdef _WIN32
        /* A self-test has sample fans: what it changes must never reach the ones in this PC */
        if(!TrapShackSmokeTest::Enabled())
        {
            answer = TrapShackFanHost::Transact(request.toStdString(), 1500);
        }
#endif

        QJsonObject reply = QJsonDocument::fromJson(QByteArray::fromStdString(answer)).object();

        if(request == CATCH_UP_REQUEST)
        {
            QMetaObject::invokeMethod(this, [this, reply]() { emit CaughtUp(reply); }, Qt::QueuedConnection);
        }
        else if(reply.isEmpty())
        {
            QMetaObject::invokeMethod(this, [this]() { emit Unreachable(); }, Qt::QueuedConnection);
        }
        else
        {
            QMetaObject::invokeMethod(this, [this, reply]() { emit Reply(reply); }, Qt::QueuedConnection);
        }
    }
}
