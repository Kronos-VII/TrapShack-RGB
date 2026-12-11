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
#include <QJsonArray>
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

QString TrapShackDiagnostics::Summary(const Facts& facts)
{
    QString     text;
    QTextStream out(&text);

    out << "TrapShack RGB " << facts.version << "\n";
    out << "Windows: " << QSysInfo::prettyProductName() << " (" << QSysInfo::currentCpuArchitecture() << ")\n";
    out << "Background service: " << facts.service << "\n";

    /*-----------------------------------------------------*\
    | Fans                                                  |
    \*-----------------------------------------------------*/
    if(facts.fans.isEmpty())
    {
        out << "\nFans: no answer from Fan Control\n";
    }
    else
    {
        out << "\nFans: " << (facts.fans.value("enabled").toBool() ? "on" : "off")
            << ", preset " << facts.fans.value("preset").toString()
            << ", CPU " << (facts.fans.value("cpu").isDouble() ? QString::number(facts.fans.value("cpu").toDouble(), 'f', 0) + " C" : QString("no reading"))
            << ", GPU " << (facts.fans.value("gpu").isDouble() ? QString::number(facts.fans.value("gpu").toDouble(), 'f', 0) + " C" : QString("no reading")) << "\n";

        if(!facts.fans.value("error").toString().isEmpty())
        {
            out << "  Note: " << facts.fans.value("error").toString() << "\n";
        }

        for(const QJsonValue& value : facts.fans.value("fans").toArray())
        {
            QJsonObject fan = value.toObject();
            out << "  - " << fan.value("name").toString() << " (" << fan.value("hardware").toString() << ")"
                << ": " << fan.value("mode").toString()
                << ", " << QString::number(fan.value("rpm").toDouble(), 'f', 0) << " RPM"
                << ", " << QString::number(fan.value("percent").toDouble(), 'f', 0) << "%"
                << (fan.value("pump").toBool() ? ", pump" : "") << "\n";
        }
    }

    /*-----------------------------------------------------*\
    | Coolers                                               |
    \*-----------------------------------------------------*/
    out << "\nCoolers (" << facts.coolers.size() << "):\n";
    for(const QVariant& entry : facts.coolers)
    {
        QVariantMap cooler = entry.toMap();
        QVariantMap reading = cooler.value("reading").toMap();
        out << "  - " << cooler.value("name").toString() << " [" << cooler.value("key").toString() << "]"
            << ": " << cooler.value("state").toString()
            << ", control " << (cooler.value("control").toBool() ? "on" : "off")
            << ", Armoury pause " << (cooler.value("pause_armoury").toBool() ? "on" : "off")
            << ", screen " << cooler.value("mode").toString()
            << ", firmware " << (cooler.value("firmware").toString().isEmpty() ? QString("-") : cooler.value("firmware").toString());
        if(!reading.isEmpty())
        {
            out << ", liquid " << reading.value("coolant").toString() << " C"
                << ", pump " << reading.value("pump_rpm").toString() << " RPM";
        }
        out << "\n";
    }

    /*-----------------------------------------------------*\
    | Devices                                               |
    \*-----------------------------------------------------*/
    out << "\nDevices (" << facts.devices.size() << "):\n";
    for(RGBController* controller : facts.devices)
    {
        out << "  - " << QString::fromStdString(controller->GetName())
            << " | " << QString::fromStdString(controller->GetVendor())
            << " | " << controller->GetLEDCount() << " LEDs, " << controller->GetZoneCount() << " zones\n";
    }

    /*-----------------------------------------------------*\
    | Nothing that names you: the user folder is hidden     |
    \*-----------------------------------------------------*/
    out.flush();
    QString home = QDir::homePath();
    if(home.length() > 3)
    {
        text.replace(home, "%USERPROFILE%", Qt::CaseInsensitive);
        text.replace(QDir::toNativeSeparators(home), "%USERPROFILE%", Qt::CaseInsensitive);
    }
    return(text);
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
