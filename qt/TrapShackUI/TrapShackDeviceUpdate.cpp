/*---------------------------------------------------------*\
| TrapShackDeviceUpdate.cpp                                 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackDeviceUpdate.h"
#include "TrapShackConflicts.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"

#include <QApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#include "TrapShackService.h"
#endif

/*---------------------------------------------------------*\
| What to do, by the maker's own description                |
\*---------------------------------------------------------*/
struct Guidance
{
    QString     app;
    QString     page;
    QString     page_name;
    QString     done;
    QStringList steps;
};

static Guidance GuidanceFor(TrapShackFirmware::Route route, const TrapShackFirmware::Hub& hub)
{
    const QString model  = QString::fromStdString(hub.model);
    const QString newest = QString::fromStdString(TrapShackFirmware::Listed(hub.pid));

    switch(route)
    {
        case TrapShackFirmware::ROUTE_ARMOURY:
            return { "Armoury Crate", "https://rog.asus.com/armoury-crate/", "Get Armoury Crate", "I'm done, and I closed Armoury Crate",
            {
                "Wait a minute, then open Armoury Crate from the Start menu. Its services, if TrapShack had paused them, are starting again.",
                "Open its Update Center and check for updates.",
                QString("If it lists new firmware for your %1, start only that one. If it doesn't, there is nothing to update.").arg(model),
                "Wait until it says it's done. Don't close it, unplug anything or turn off the PC before that. The pump may get louder meanwhile.",
                "Close Armoury Crate, then come back here.",
            } };

        case TrapShackFirmware::ROUTE_LCONNECT:
            return { "L-Connect 3", "https://lian-li.com/l-connect3/", "Get L-Connect 3", "I'm done, and I quit L-Connect 3",
            {
                "Open L-Connect 3 and wait until your fans show up in it.",
                "In its settings, go to the update page and check for updates.",
                "If it lists new firmware for your wireless fans or their receiver, download it there. If it doesn't, there is nothing to update.",
                "Wait until it says it's done. Don't unplug anything or turn off the PC. If it stays at 100% for over a minute, Lian Li says to close L-Connect 3, open it again and start the update again.",
                "Quit L-Connect 3 from its icon next to the clock, then come back here.",
            } };

        default:
            return { "the update tool", TrapShackFirmware::LIST_PAGE, "Open Lian Li's page", "The tool says the update is done, and I closed it",
            {
                "Open Lian Li's page. Under \"FW UPDATE - Wired Controllers\", download \"FW Update tools\".",
                QString("Unzip the tool, start it and choose Scan Device. Pick %1. If that exact name isn't there, stop.").arg(model),
                QString("Choose Browse and pick the newest file for %1 in the tool's own folder (Lian Li lists %2). Check the name twice: an update can't be undone.").arg(model, newest),
                "Choose Start Update. Don't unplug anything or turn off the PC until the tool says it's done.",
                "Close the tool, then come back here.",
            } };
    }
}

/*---------------------------------------------------------*\
| The guide                                                 |
\*---------------------------------------------------------*/
TrapShackDeviceUpdateDialog::TrapShackDeviceUpdateDialog(const TrapShackDeviceUpdate::Session& session, const Actions& new_actions, QWidget* parent) :
    QDialog(parent),
    hub(session.hub),
    route(session.route),
    actions(new_actions)
{
    const Guidance guidance = GuidanceFor(route, hub);

    setWindowTitle("TrapShack RGB device update");
    setObjectName("DeviceUpdateDialog");

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 26, 28, 22);
    layout->setSpacing(0);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    layout->addStrut(544);      /* as wide on every step */

    QHBoxLayout* header = new QHBoxLayout();
    header->setSpacing(16);

    QLabel* logo = new QLabel(this);
    logo->setFixedSize(48, 48);
    logo->setPixmap(TrapShackUi::LoadLogo(48, devicePixelRatioF(), false));

    headline = TrapShackUi::MakeLabel(QString(), "DialogTitle", this);
    headline->setWordWrap(true);

    header->addWidget(logo, 0, Qt::AlignTop);
    header->addWidget(headline, 1);
    layout->addLayout(header);
    layout->addSpacing(14);

    text = TrapShackUi::MakeLabel(QString(), "CardText", this);
    text->setWordWrap(true);
    layout->addWidget(text);

    /*-----------------------------------------------------*\
    | The maker's own steps                                 |
    \*-----------------------------------------------------*/
    steps = new QWidget(this);
    QVBoxLayout* list = new QVBoxLayout(steps);
    list->setContentsMargins(0, 16, 0, 0);
    list->setSpacing(10);

    int number = 1;
    for(const QString& line : guidance.steps)
    {
        QHBoxLayout* row = new QHBoxLayout();
        row->setSpacing(12);

        QLabel* count = TrapShackUi::MakeLabel(QString::number(number++), "CardText", steps);
        QLabel* words = TrapShackUi::MakeLabel(line, "CardText", steps);
        count->setFixedWidth(12);
        words->setWordWrap(true);

        row->addWidget(count, 0, Qt::AlignTop);
        row->addWidget(words, 1);
        list->addLayout(row);
    }
    layout->addWidget(steps);

    warning = TrapShackUi::MakeLabel("TrapShack's background service started again and may talk to the device. Don't start an update now. "
                                     "If one is running, let it finish and don't unplug anything.", "CardText", this);
    warning->setWordWrap(true);
    warning->setContentsMargins(0, 14, 0, 0);
    warning->setStyleSheet(QString("color: %1;").arg(TrapShackTheme::Warning().name()));
    layout->addWidget(warning);

    layout->addSpacing(18);
    finished = new QCheckBox(guidance.done, this);
    layout->addWidget(finished);
    layout->addSpacing(18);

    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(10);

    back = new QPushButton(this);
    page = new QPushButton(guidance.page_name, this);
    next = new QPushButton(this);
    next->setObjectName("next");

    TrapShackUi::SetVariant(back, "ghost");
    TrapShackUi::SetVariant(next, "primary");

    for(QPushButton* button : { back, page, next })
    {
        button->setCursor(Qt::PointingHandCursor);
        button->setAutoDefault(false);
    }

    buttons->addWidget(back);
    buttons->addStretch(1);
    buttons->addWidget(page);
    buttons->addWidget(next);
    layout->addLayout(buttons);

    watch = new QTimer(this);
    watch->setInterval(2000);

    connect(watch,    &QTimer::timeout,         this, &TrapShackDeviceUpdateDialog::Watch);
    connect(page,     &QPushButton::clicked,    this, [this, url = guidance.page]() { actions.open_page(url); });
    connect(finished, &QCheckBox::toggled,      next, &QWidget::setEnabled);
    connect(back,     &QPushButton::clicked,    this, &TrapShackDeviceUpdateDialog::reject);
    connect(next,     &QPushButton::clicked,    this, [this]()
    {
        switch(state)
        {
            case STATE_REFUSED: LetGo();    break;
            case STATE_GUIDE:   Finish();   break;
            default:            Reopen();   break;
        }
    });

    Show(STATE_LETTING_GO, QString(), QString());
}

void TrapShackDeviceUpdateDialog::Show(State new_state, const QString& new_headline, const QString& new_text)
{
    state = new_state;

    const bool busy  = (state == STATE_LETTING_GO || state == STATE_READING);
    const bool guide = (state == STATE_GUIDE);

    headline->setText(new_headline);
    text->setText(new_text);
    steps->setVisible(guide);
    page->setVisible(guide);
    finished->setVisible(guide);
    warning->setVisible(false);

    back->setText(guide ? "Stop without updating" : "Back to TrapShack");
    back->setVisible(guide || state == STATE_REFUSED);
    next->setText(state == STATE_REFUSED ? "Try again" : guide && route == TrapShackFirmware::ROUTE_TOOL ? "Check the version" : guide ? "Finish" : "Open TrapShack RGB");
    next->setVisible(!busy);
    next->setEnabled(!guide || finished->isChecked());

    guide ? watch->start() : watch->stop();
}

void TrapShackDeviceUpdateDialog::LetGo()
{
    Show(STATE_LETTING_GO, "Letting go of your devices", "Your fans go back to the motherboard and your cooler to a safe speed. Windows asks for permission to stop the background service.");

    QPointer<TrapShackDeviceUpdateDialog> self(this);
    std::thread([self, let_go = actions.let_go]()
    {
        const QString problem = let_go();
        QMetaObject::invokeMethod(qApp, [self, problem]()
        {
            if(!self) return;
            if(problem.isEmpty()) self->Guide();
            else                  self->Show(STATE_REFUSED, "Not ready for an update", problem + " Nothing was changed on your devices.");
        }, Qt::QueuedConnection);
    }).detach();
}

void TrapShackDeviceUpdateDialog::Guide()
{
    const QString has = hub.version.empty() ? QString() : QString("It has %1. ").arg(QString::fromStdString(hub.version));

    Show(STATE_GUIDE, QString("Update your %1").arg(QString::fromStdString(hub.model)),
         has + "TrapShack has let go of every device and stays off them until you finish here. "
               "Fans and pump may slow down or stop during an update, so leave games and heavy work for later.");
    Watch();
}

void TrapShackDeviceUpdateDialog::Watch()
{
    warning->setVisible(!actions.hands_off());
}

void TrapShackDeviceUpdateDialog::Finish()
{
    /*-----------------------------------------------------*\
    | The service reads a cooler's version, so the page     |
    | shows it once TrapShack is back                       |
    \*-----------------------------------------------------*/
    if(route != TrapShackFirmware::ROUTE_TOOL)
    {
        if(!actions.still_open() || SureNothingRuns())
        {
            /* What it had, for the page to compare with */
            TrapShackTheme::Settings()->setValue("firmware_visit/" + QString::fromStdString(hub.path), QString::fromStdString(hub.version));
            TrapShackTheme::Settings()->sync();
            Show(STATE_DONE, "That's all", "TrapShack takes your devices back when it opens. Settings, Device Updates then shows what it can read of the version.");
        }
        return;
    }

    Show(STATE_READING, "Reading the version", "This takes a few seconds.");

    QPointer<TrapShackDeviceUpdateDialog> self(this);
    std::thread([self, read = actions.read]()
    {
        const std::vector<TrapShackFirmware::Hub> now = read();
        QMetaObject::invokeMethod(qApp, [self, now]() { if(self) self->Result(now); }, Qt::QueuedConnection);
    }).detach();
}

void TrapShackDeviceUpdateDialog::Result(const std::vector<TrapShackFirmware::Hub>& now)
{
    const QString model = QString::fromStdString(hub.model);
    const QString was   = QString::fromStdString(hub.version);
    std::string   version;

    switch(TrapShackFirmware::OutcomeOf(hub, now, version))
    {
        case TrapShackFirmware::OUTCOME_UPDATED:
            Show(STATE_DONE, "Updated", QString("Your %1 went from %2 to %3. TrapShack takes your lights and fans back when it opens.").arg(model, was, QString::fromStdString(version)));
            break;

        case TrapShackFirmware::OUTCOME_SAME:
            Show(STATE_DONE, "The version is still the same", QString("Your %1 still has %2 and is answering. If the tool said it was done, restart the PC and look again in Device Updates.").arg(model, was));
            break;

        case TrapShackFirmware::OUTCOME_MISSING:
            Show(STATE_DONE, "The controller isn't showing up", QString("Your %1 didn't answer. Restart the PC first. If the tool then lists it as an unknown device, Lian Li says to connect only that controller and update it again with the right file. "
                                                                     "Lian Li's support can help before you try.").arg(model));
            break;

        case TrapShackFirmware::OUTCOME_UNCLEAR:
            Show(STATE_DONE, "The version can't be told", QString("TrapShack couldn't tell which version your %1 has now. Restart the PC and look again in Device Updates.").arg(model));
            break;
    }
}

void TrapShackDeviceUpdateDialog::Reopen()
{
    watch->stop();
    actions.reopen();
    accept();
}

bool TrapShackDeviceUpdateDialog::SureNothingRuns()
{
    const QString app = GuidanceFor(route, hub).app;

    QMessageBox box(this);
    box.setWindowTitle("TrapShack RGB");
    box.setIcon(QMessageBox::Warning);
    box.setText(route != TrapShackFirmware::ROUTE_TOOL && actions.still_open() ? QString("%1 is still open. Is an update running?").arg(app)
                                                                               : QString("Is an update still running?"));
    box.setInformativeText(QString("TrapShack takes your devices back next. Doing that during an update could damage the device. Close %1 first.").arg(app));
    QPushButton* stay = box.addButton("Keep waiting", QMessageBox::RejectRole);
    QPushButton* go   = box.addButton("No update is running", QMessageBox::AcceptRole);
    box.setDefaultButton(stay);
    box.setEscapeButton(stay);
    box.exec();

    return(box.clickedButton() == go);
}

void TrapShackDeviceUpdateDialog::reject()
{
    if(state == STATE_LETTING_GO || state == STATE_READING)
    {
        return;
    }

    if(state == STATE_GUIDE && !SureNothingRuns())
    {
        return;
    }

    Reopen();
}

/* Opening the app again brings the guide to the front */
bool TrapShackDeviceUpdateDialog::nativeEvent(const QByteArray& type, void* message, qintptr* result)
{
    if(TrapShackWindow::AskedToShow(message))
    {
        showNormal();
        raise();
        activateWindow();
        return(true);
    }
    return(QDialog::nativeEvent(type, message, result));
}

/*---------------------------------------------------------*\
| Beginning, carrying on, ending                            |
\*---------------------------------------------------------*/
namespace TrapShackDeviceUpdate
{
#ifdef _WIN32
static QString SessionFile()
{
    return(QDir(QString::fromStdWString(TrapShackService::GetUserConfigDir())).filePath("device-update.ini"));
}

static bool ServiceHasDevices()
{
    TrapShackService::State state = TrapShackService::QueryState();
    return(state != TrapShackService::STATE_STOPPED && state != TrapShackService::STATE_NOT_INSTALLED);
}

bool Save(const Session& session)
{
    QSettings file(SessionFile(), QSettings::IniFormat);
    file.setValue("pid",     session.hub.pid);
    file.setValue("model",   QString::fromStdString(session.hub.model));
    file.setValue("version", QString::fromStdString(session.hub.version));
    file.setValue("path",    QString::fromStdString(session.hub.path));
    file.setValue("service", session.service);
    file.setValue("route",   (int)session.route);
    file.sync();
    return(file.status() == QSettings::NoError);
}

static Session Load()
{
    QSettings file(SessionFile(), QSettings::IniFormat);
    Session   session;
    session.hub.pid     = (unsigned short)file.value("pid").toUInt();
    session.hub.model   = file.value("model").toString().toStdString();
    session.hub.version = file.value("version").toString().toStdString();
    session.hub.path    = file.value("path").toString().toStdString();
    session.service     = file.value("service").toBool();
    session.route       = (TrapShackFirmware::Route)file.value("route", (int)TrapShackFirmware::ROUTE_TOOL).toInt();
    return(session);
}

/* A restart of the PC ends it: everything runs again after that */
bool Waiting()
{
    if(!QFile::exists(SessionFile()))
    {
        return(false);
    }
    const QDateTime started = QDateTime::currentDateTime().addMSecs(-(qint64)GetTickCount64());
    if(ServiceHasDevices() || QFileInfo(SessionFile()).lastModified() < started)
    {
        QFile::remove(SessionFile());
        return(false);
    }
    return(true);
}

static QString LetGoOfDevices(const Session& session)
{
    int result = TrapShackService::RunElevated(L"--service-stop");

    if(result == -1)
    {
        return("Windows didn't get permission to stop the background service.");
    }
    if(result != 0 || ServiceHasDevices())
    {
        return(QString("The background service didn't stop (error %1).").arg(result));
    }

    /* Opening the app while the service was still there took the mark away */
    if(!Save(session))
    {
        return("TrapShack couldn't note that an update is in progress.");
    }
    return(QString());
}

static bool StillOpen(TrapShackFirmware::Route route)
{
    for(const TrapShackConflicts::App& app : TrapShackConflicts::Running({}))
    {
        for(const QString& program : app.processes)
        {
            if(TrapShackFirmware::IsWindowOf(route, program.toStdString()))
            {
                return(true);
            }
        }
    }
    return(false);
}

int Run(int argc, char* argv[], unsigned long old_pid)
{
    if(old_pid != 0)
    {
        TrapShackService::WaitForProcessExit(old_pid, 30000);
    }

    /* The app is still there after all: it keeps its devices, and nothing is begun */
    if(TrapShackWindow::ActivateExistingInstance())
    {
        if(old_pid != 0) QFile::remove(SessionFile());
        return(EXIT_FAILURE);
    }

    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication a(argc, argv);
    QApplication::setApplicationName("TrapShack RGB");
    QApplication::setApplicationDisplayName("TrapShack RGB");
    QApplication::setOrganizationName("TrapShack");
    QApplication::setWindowIcon(QIcon(QPixmap::fromImage(TrapShackTheme::TintedLogo(":/images/logo.png", TrapShackTheme::Get()->Accent()))));
    TrapShackTheme::Get()->ApplyToApplication();

    const Session session = Load();

    TrapShackDeviceUpdateDialog::Actions actions;
    actions.let_go    = [session]() { return(LetGoOfDevices(session)); };
    actions.hands_off = []() { return(!ServiceHasDevices()); };
    actions.still_open = [&session]() { return(StillOpen(session.route)); };
    actions.open_page = [](const QString& page) { QDesktopServices::openUrl(QUrl(page)); };
    actions.read      = []() { return(TrapShackFirmware::ReadHubs()); };
    actions.reopen    = [&session]()
    {
        QFile::remove(SessionFile());
        QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                { session.service ? "--service-handoff" : "--wait-pid", QString::number(QCoreApplication::applicationPid()) });
    };

    /* The PC must not go to sleep in the middle of an update */
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);

    TrapShackDeviceUpdateDialog dialog(session, actions);
    TrapShackWindow::StandIn(&dialog);

    if(ServiceHasDevices()) dialog.LetGo();
    else                    dialog.Guide();

    dialog.exec();
    return(EXIT_SUCCESS);
}
#else
/* The makers' tools are Windows programs */
bool    Save(const Session&)                { return(false); }
bool    Waiting()                           { return(false); }
int     Run(int, char*[], unsigned long)    { return(EXIT_FAILURE); }
#endif
}
