/*---------------------------------------------------------*\
| TrapShackConflicts.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackConflicts.h"
#include "TrapShackTheme.h"

#include <QSettings>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#endif

namespace TrapShackConflicts
{

namespace
{
    struct Known
    {
        const char* id;
        const char* name;
        const char* processes;      /* exe name prefixes, lower case, '|' separated */
        const char* services;       /* service name/display keywords, lower case, '|' separated */
        const char* vendors;        /* device brands it fights over, '|' separated; empty = everything */
        const char* affects;
        const char* advice;
    };

    const Known KNOWN[] =
    {
        { "armourycrate", "ASUS Armoury Crate",
          "armourycrate|armourysocketserver|armouryhtmldebugserver|armouryswagent|asus_framework|aurawallpaper|roglive",
          "lightingservice|armourycrateservice|rog live",
          "",
          "RAM and graphics card lighting (it shares their connection), and ASUS Ryujin III coolers: it takes the cooler's replies.",
          "TrapShack can now run the Ryujin III pump, fan and screen itself (Screens page), and pause Armoury Crate while it does. "
          "If you keep it for other things, turn off Aura Sync for the devices TrapShack runs." },

        { "icue", "Corsair iCUE",
          "icue|corsair.service|corsairdeviceplugin",
          "corsairservice|corsair service|icue",
          "corsair",
          "Corsair RAM, coolers, fans and peripherals.",
          "Quit iCUE (and its tray icon), or in iCUE turn off control of the devices TrapShack runs." },

        { "gigabyte", "Gigabyte Control Center / RGB Fusion",
          "gcc|gigabytecontrolcenter|rgbfusion|gbt_rgb|aorus",
          "rgb fusion|rgbfusion|gcc service",
          "gigabyte|aorus",
          "Gigabyte motherboard, graphics card and RAM lighting.",
          "Close Control Center, or uninstall its RGB Fusion module. Fan and BIOS tools in it are fine." },

        { "msi", "MSI Center / Mystic Light",
          "msi center|msi.centralserver|mysticlight|mystic_light",
          "msi.centralserver|mystic|msi center|msi_center",
          "msi",
          "MSI motherboard and graphics card lighting.",
          "Remove the Mystic Light feature in MSI Center, or quit MSI Center." },

        { "polychrome", "ASRock Polychrome RGB",
          "polychrome",
          "polychrome",
          "asrock",
          "ASRock motherboard lighting.",
          "Quit Polychrome RGB." },

        { "lconnect", "Lian Li L-Connect 3",
          "l-connect|lconnect|lianli",
          "l-connect|lconnect|lian li",
          "",
          "Lian Li wireless fans, UNI HUBs and Strimers: it locks their receiver.",
          "Quit L-Connect 3 including its tray icon. Your Lian Li devices then show up here within a few seconds." },

        { "nzxt", "NZXT CAM",
          "nzxt cam",
          "",
          "nzxt",
          "NZXT coolers, fans and lighting controllers.",
          "Quit NZXT CAM, or turn off its lighting control." },

        { "razer", "Razer Synapse",
          "razer synapse|razerappengine|razercentral|rzchromasdk",
          "razer chroma|razer synapse",
          "razer",
          "Razer keyboards, mice and accessories.",
          "Usually fine. If a Razer device keeps switching back, turn off Chroma Connect in Synapse." },

        { "ghub", "Logitech G HUB",
          "lghub",
          "lghub",
          "logitech",
          "Logitech keyboards, mice and headsets.",
          "Quit G HUB, or leave the Logitech devices to G HUB and exclude them here." },

        { "steelseries", "SteelSeries GG",
          "steelseriesgg|steelseriesengine",
          "",
          "steelseries",
          "SteelSeries keyboards, mice and headsets.",
          "Quit SteelSeries GG, or set the devices to their saved profile there." },

        { "wootility", "Wootility",
          "wootility",
          "",
          "wooting",
          "Your Wooting keyboard's lighting, but only while Wootility is open.",
          "Fine to keep: close it after changing keyboard settings." },

        { "signalrgb", "SignalRGB",
          "signalrgb",
          "signalrgb",
          "",
          "Every RGB device in the PC.",
          "Only one RGB app should run the lights. Quit SignalRGB (and stop it starting with Windows)." },

        { "openrgb", "Another RGB app",
          "openrgb",
          "",
          "",
          "Every RGB device in the PC.",
          "Only one RGB app should run the lights. Quit the other one, and stop it starting with Windows." },

        { "hwinfo", "HWiNFO",
          "hwinfo",
          "",
          "corsair|g.skill|kingston|teamgroup|crucial|patriot|adata|xpg|hyperx",
          "RAM lighting: it reads the same connection (SMBus) and can make RAM flicker.",
          "If your RAM lighting flickers, turn off SMBus support in HWiNFO's settings." },

        { "pny", "PNY VelocityX",
          "velocityx",
          "",
          "pny",
          "PNY graphics card lighting.",
          "Quit VelocityX, or leave the card's lighting to TrapShack." },

        { "ttrgb", "Thermaltake TT RGB Plus",
          "tt rgb plus|ttrgbplus",
          "",
          "thermaltake",
          "Thermaltake fans, coolers and controllers.",
          "Quit TT RGB Plus." },

        { "masterplus", "Cooler Master MasterPlus",
          "masterplus",
          "",
          "cooler master",
          "Cooler Master coolers, fans and peripherals.",
          "Quit MasterPlus." },

        { "ngenuity", "HyperX NGENUITY",
          "ngenuity",
          "",
          "hyperx",
          "HyperX RAM and peripherals.",
          "Quit NGENUITY." },

        { "awcc", "Alienware Command Center",
          "awcc|alienwarefx",
          "awcc",
          "alienware|dell",
          "Alienware and Dell lighting.",
          "Turn off AlienFX lighting in Command Center." },
    };

    [[maybe_unused]] QStringList Split(const char* text)
    {
        return(QString(text).split('|', Qt::SkipEmptyParts));
    }

#ifdef _WIN32
    QStringList RunningProcesses()
    {
        QStringList names;
        HANDLE      snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

        if(snapshot == INVALID_HANDLE_VALUE)
        {
            return(names);
        }

        PROCESSENTRY32W entry;
        entry.dwSize = sizeof(entry);

        for(BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry))
        {
            names.append(QString::fromWCharArray(entry.szExeFile).toLower());
        }

        CloseHandle(snapshot);
        return(names);
    }

    /*-----------------------------------------------------*\
    | Running services as "name|display name", lower case   |
    \*-----------------------------------------------------*/
    QStringList RunningServices(QStringList* names)
    {
        QStringList haystacks;
        SC_HANDLE   scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE);

        if(scm == NULL)
        {
            return(haystacks);
        }

        DWORD needed = 0, count = 0, resume = 0;
        EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, NULL, 0, &needed, &count, &resume, NULL);

        std::vector<BYTE> buffer(needed + 4096);
        resume = 0;

        if(EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, buffer.data(), (DWORD)buffer.size(), &needed, &count, &resume, NULL))
        {
            ENUM_SERVICE_STATUS_PROCESSW* services = (ENUM_SERVICE_STATUS_PROCESSW*)buffer.data();

            for(DWORD i = 0; i < count; i++)
            {
                QString name    = QString::fromWCharArray(services[i].lpServiceName);
                QString display = services[i].lpDisplayName ? QString::fromWCharArray(services[i].lpDisplayName) : QString();

                if((name + display).contains("trapshack", Qt::CaseInsensitive))
                {
                    continue;
                }

                haystacks.append((name + " " + display).toLower());
                names->append(name);
            }
        }

        CloseServiceHandle(scm);
        return(haystacks);
    }
#endif
}

bool IsIgnored(const QString& id)
{
    return(TrapShackTheme::Settings()->value("conflicts/ignored").toStringList().contains(id));
}

void SetIgnored(const QString& id, bool ignored)
{
    QStringList list = TrapShackTheme::Settings()->value("conflicts/ignored").toStringList();

    list.removeAll(id);
    if(ignored)
    {
        list.append(id);
    }

    TrapShackTheme::Settings()->setValue("conflicts/ignored", list);
    TrapShackTheme::Settings()->sync();
}

std::vector<App> Running(const QStringList& vendors)
{
    std::vector<App> found;

    /*-----------------------------------------------------*\
    | Screenshot runs: a few made-up ones, so the screens   |
    | that list them can be checked for anything cut off    |
    \*-----------------------------------------------------*/
    if(qEnvironmentVariableIsSet("TRAPSHACK_FAKE_CONFLICTS"))
    {
        for(const Known& known : KNOWN)
        {
            QString id(known.id);
            if(id == "lconnect" || id == "icue" || id == "armourycrate" || id == "signalrgb")
            {
                App app;
                app.id = known.id; app.name = known.name; app.affects = known.affects; app.advice = known.advice;
                app.processes << QString(id + ".exe");
                app.relevant = true;
                app.ignored  = IsIgnored(app.id);
                found.push_back(app);
            }
        }
        return(found);
    }

#ifdef _WIN32
    QStringList processes     = RunningProcesses();
    QStringList service_names;
    QStringList services      = RunningServices(&service_names);
    QString     vendor_text   = vendors.join("|").toLower();

    for(const Known& known : KNOWN)
    {
        App app;
        bool running = false;

        for(const QString& prefix : Split(known.processes))
        {
            for(const QString& process : processes)
            {
                if(process.startsWith(prefix) && !app.processes.contains(process))
                {
                    running = true;
                    app.processes.append(process);
                }
            }
        }

        for(const QString& keyword : Split(known.services))
        {
            for(int i = 0; i < services.size(); i++)
            {
                if(services[i].contains(keyword) && !app.services.contains(service_names[i]))
                {
                    running = true;
                    app.services.append(service_names[i]);
                }
            }
        }

        if(!running)
        {
            continue;
        }

        QStringList brands = Split(known.vendors);
        bool        relevant = brands.isEmpty();

        for(const QString& brand : brands)
        {
            if(vendor_text.contains(brand))
            {
                relevant = true;
                break;
            }
        }

        app.id       = known.id;
        app.name     = known.name;
        app.affects  = known.affects;
        app.advice   = known.advice;
        app.relevant = relevant;
        app.ignored  = IsIgnored(app.id);

        found.push_back(app);
    }
#else
    (void)vendors;
#endif

    return(found);
}

std::vector<App> Active(const QStringList& vendors)
{
    std::vector<App> active;

    for(const App& app : Running(vendors))
    {
        if(app.relevant && !app.ignored)
        {
            active.push_back(app);
        }
    }

    return(active);
}

}
