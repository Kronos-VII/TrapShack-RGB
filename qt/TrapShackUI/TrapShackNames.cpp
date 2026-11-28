/*---------------------------------------------------------*\
| TrapShackNames.cpp                                        |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackNames.h"
#include "TrapShackLighting.h"
#include "TrapShackTheme.h"
#include "RGBController.h"

#include <QCryptographicHash>
#include <QSettings>

namespace TrapShackNames
{

static QString Key(RGBController* controller)
{
    QByteArray id = QByteArray::fromStdString(TrapShackLighting::ControllerKey(controller));
    return(QString("device_names/") + QString::fromLatin1(QCryptographicHash::hash(id, QCryptographicHash::Md5).toHex()));
}

QString OriginalName(RGBController* controller)
{
    return(controller ? QString::fromStdString(controller->GetDisplayName()) : QString());
}

QString Name(RGBController* controller)
{
    if(controller == nullptr)
    {
        return(QString());
    }

    QString custom = TrapShackTheme::Settings()->value(Key(controller)).toString().trimmed();
    return(custom.isEmpty() ? OriginalName(controller) : custom);
}

bool HasCustomName(RGBController* controller)
{
    return(controller && !TrapShackTheme::Settings()->value(Key(controller)).toString().trimmed().isEmpty());
}

void SetName(RGBController* controller, const QString& name)
{
    if(controller == nullptr)
    {
        return;
    }

    QString clean = name.trimmed().left(40);

    if(clean.isEmpty() || clean == OriginalName(controller))
    {
        TrapShackTheme::Settings()->remove(Key(controller));
    }
    else
    {
        TrapShackTheme::Settings()->setValue(Key(controller), clean);
    }

    TrapShackTheme::Settings()->sync();
}

}
