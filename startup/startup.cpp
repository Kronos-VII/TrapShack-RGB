/*---------------------------------------------------------*\
| startup.cpp                                               |
|                                                           |
|   Startup for the TrapShack RGB application               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "cli.h"
#include "ResourceManager.h"
#include "NetworkServer.h"
#include "startup.h"

#include <QApplication>
#include <QSessionManager>

#include "TrapShackWindow.h"
#include "TrapShackSmokeTest.h"

#ifdef __APPLE__
#include "macutils.h"
#endif

#ifdef __linux__
#include <csignal>
#endif

/******************************************************************************************\
*                                                                                          *
*   Linux signal handler                                                                   *
*                                                                                          *
\******************************************************************************************/
#ifdef __linux__
void sigHandler(int s)
{
    std::signal(s, SIG_DFL);
    qApp->quit();
}
#endif

/******************************************************************************************\
*                                                                                          *
*   startup                                                                                *
*                                                                                          *
*       Opens the main windows or starts the server                                        *
*                                                                                          *
\******************************************************************************************/
int startup(int argc, char* argv[], unsigned int ret_flags)
{
    /*-----------------------------------------------------*\
    | Initialize exit value, which will be returned on exit |
    | in main()                                             |
    \*-----------------------------------------------------*/
    int exitval = EXIT_SUCCESS;

    /*-----------------------------------------------------*\
    | Before opening GUI, wait for automatic connection so  |
    | that settings and profiles can be updated from server |
    \*-----------------------------------------------------*/
    ResourceManager::get()->WaitForInitialization();

    /*-----------------------------------------------------*\
    | If the command line parser indicates that the GUI     |
    | should run, or if there were no command line          |
    | arguments, start the GUI.                             |
    \*-----------------------------------------------------*/
    if(ret_flags & RET_FLAG_START_GUI)
    {
        LOG_TRACE("[main] initializing GUI");

        /*-------------------------------------------------*\
        | Enable high DPI scaling support (Qt5 only)        |
        \*-------------------------------------------------*/
        #if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps,    true);
            QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling, true);
        #endif

        /*-------------------------------------------------*\
        | Enable high DPI fractional scaling support on     |
        | Windows                                           |
        \*-------------------------------------------------*/
        #if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0) && defined(Q_OS_WIN)
            QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
        #endif

        /*-------------------------------------------------*\
        | Create Qt application                             |
        \*-------------------------------------------------*/
        QApplication a(argc, argv);
        QApplication::setApplicationName("TrapShack RGB");
        QApplication::setApplicationDisplayName("TrapShack RGB");
        QApplication::setOrganizationName("TrapShack");
        QGuiApplication::setDesktopFileName("TrapShackRGB");

        /*-------------------------------------------------*\
        | The window may live in the tray; closing a dialog |
        | while it is hidden must not quit the app          |
        \*-------------------------------------------------*/
        QApplication::setQuitOnLastWindowClosed(false);
        LOG_TRACE("[startup] QApplication created");

#ifndef QT_NO_SESSIONMANAGER
        /*-------------------------------------------------*\
        | TrapShack RGB has its own Start at Login setting.  A |
        | session manager restoring it on top of that       |
        | starts a second instance that probes the same     |
        | devices concurrently with the first one           |
        \*-------------------------------------------------*/
        QObject::connect(&a, &QGuiApplication::saveStateRequest, [](QSessionManager& manager)
        {
            manager.setRestartHint(QSessionManager::RestartNever);
        });
#endif

        /*-------------------------------------------------*\
        | Main UI widget                                    |
        \*-------------------------------------------------*/
        TrapShackWindow dlg;
        LOG_TRACE("[startup] Window created");

        if(ret_flags & RET_FLAG_START_MINIMIZED)
        {
#ifdef __APPLE__
            MacUtils::ToggleApplicationDocklessState(false);
#endif
            dlg.StartMinimized();
        }
        else
        {
            dlg.show();
        }

        TrapShackSmokeTest::Start(&dlg);

        LOG_TRACE("[main] Ready to exec() the dialog");

#ifdef __linux__
        std::signal(SIGINT,  sigHandler);
        std::signal(SIGTERM, sigHandler);
#endif

        exitval = a.exec();
    }
    else
    {
        /*-------------------------------------------------*\
        | If no GUI is needed, we let the background        |
        | threads run as long as they need, but we need to  |
        | AT LEAST wait for initialization to finish        |
        \*-------------------------------------------------*/
        ResourceManager::get()->WaitForInitialization();

        if(ret_flags & RET_FLAG_START_SERVER)
        {
            NetworkServer* server = ResourceManager::get()->GetServer();
            if(server)
            {
                exitval = !server->GetOnline();
            }
            else
            {
                exitval = EXIT_FAILURE;
            }
        }
    }

    return(exitval);
}
