/*---------------------------------------------------------*\
| TrapShackDiagnostics.cpp                                  |
|                                                           |
|   Diagnostics folder for support, and turning off other   |
|   RGB apps' services                                       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackDiagnostics.h"
#include "ResourceManager.h"
#include "RGBController.h"
#ifdef _WIN32
#include "TrapShackService.h"
#endif

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTextStream>
#include <thread>

namespace
{
    void CopyNewest(const QString& from_dir, const QString& to_dir, int count)
    {
        QDir            dir(from_dir);
        QFileInfoList   files = dir.entryInfoList(QDir::Files, QDir::Time);

        QDir().mkpath(to_dir);

        for(int i = 0; (i < files.size()) && (i < count); i++)
        {
            QFile::copy(files[i].absoluteFilePath(), to_dir + "/" + files[i].fileName());
        }
    }

    void CopyConfig(const QString& config_dir, const QString& to_dir)
    {
        if(!QDir(config_dir).exists())
        {
            return;
        }

        QDir().mkpath(to_dir);

        const char* names[] = { "TrapShackRGB.json", "Configuration.json", "fans.json", "fans.log", "fans.log.old" };
        for(const char* name : names)
        {
            QString source = config_dir + "/" + name;
            if(QFile::exists(source))
            {
                QFile::copy(source, to_dir + "/" + name);
            }
        }

        CopyNewest(config_dir + "/logs", to_dir + "/logs", 3);
    }
}

QString TrapShackDiagnostics::Collect(const std::vector<RGBController*>& controllers)
{
    QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QString folder  = desktop + "/TrapShack RGB diagnostics " + QDateTime::currentDateTime().toString("yyyy-MM-dd hh-mm-ss");

    if(!QDir().mkpath(folder))
    {
        return(QString());
    }

    /*-------------------------------------------------*\
    | The app's own settings, and the background        |
    | service's (kept next to the program)              |
    \*-------------------------------------------------*/
    CopyConfig(QString::fromStdString(ResourceManager::get()->GetConfigurationDirectory().generic_u8string()), folder + "/app");
    CopyConfig(QCoreApplication::applicationDirPath() + "/service_config", folder + "/service");

    QFile summary(folder + "/summary.txt");
    if(summary.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QTextStream out(&summary);

        out << "TrapShack RGB diagnostics\n";
        out << "Created: " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
        out << "System:  " << QSysInfo::prettyProductName() << " (" << QSysInfo::currentCpuArchitecture() << ")\n\n";
        out << "Devices (" << controllers.size() << "):\n";

        for(RGBController* controller : controllers)
        {
            int mode = controller->GetActiveMode();

            out << "  - " << QString::fromStdString(controller->GetName())
                << "  |  " << QString::fromStdString(controller->GetVendor())
                << "  |  " << controller->GetLEDCount() << " LEDs, " << controller->GetZoneCount() << " zones"
                << "  |  mode: " << ((mode >= 0) ? QString::fromStdString(controller->GetModeName((unsigned int)mode)) : QString("-"))
                << "  |  " << QString::fromStdString(controller->GetLocation()) << "\n";
        }
    }

    return(folder);
}

void TrapShackDiagnostics::TurnOffServices(const QStringList& services, QObject* context, std::function<void()> done)
{
#ifdef _WIN32
    std::wstring args = L"--disable-conflicts " + services.join(",").toStdWString();
    std::thread([args, context, done]()
    {
        TrapShackService::RunElevated(args);
        QMetaObject::invokeMethod(context, [done]() { if(done) done(); }, Qt::QueuedConnection);
    }).detach();
#else
    (void)services; (void)context;
    if(done) done();
#endif
}
