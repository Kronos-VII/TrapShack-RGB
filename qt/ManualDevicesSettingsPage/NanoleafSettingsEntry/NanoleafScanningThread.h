/*---------------------------------------------------------*\
| NanoleafScanningThread.h                                  |
|                                                           |
|   TrapShack RGB Nanoleaf scanning thread                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <QThread>

class NanoleafScanningThread : public QThread
{
    Q_OBJECT

    void run();

    int SendMDNSQuery();

signals:
    void DeviceFound(QString address, int port);

public:
    void EmitDeviceFound(QString address, int port);
};
