/*---------------------------------------------------------*\
| TrapShackRGBLogConsolePage.cpp                            |
|                                                           |
|   User interface for TrapShack RGB console page           |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackRGBLogConsolePage.h"
#include "ui_TrapShackRGBLogConsolePage.h"

static void TrapShackRGBLogConsolePageLogManagerCallback(void* this_ptr, unsigned int update_reason, PLogMessage message)
{
    TrapShackRGBLogConsolePage* this_obj = (TrapShackRGBLogConsolePage*)this_ptr;

    switch(update_reason)
    {
        case LOGMANAGER_UPDATE_REASON_LOG_ENTRY:
            QMetaObject::invokeMethod(this_obj, "AddLogEntry", Qt::QueuedConnection, Q_ARG(PLogMessage, message));
            break;
    }
}

TrapShackRGBLogConsolePage::TrapShackRGBLogConsolePage(QWidget* parent) :
    QFrame(parent),
    ui(new Ui::TrapShackRGBLogConsolePage)
{
    qRegisterMetaType<PLogMessage>("PLogMessage");

    ui->setupUi(this);

    ui->ComboBoxLogLevel->blockSignals(true);
    ui->ComboBoxLogLevel->addItems({"Fatal", "Error", "Warning", "Info", "Verbose", "Debug", "Trace"});

    ui->ComboBoxLogLevel->setCurrentIndex(LogManager::get()->GetLogLevel());
    ui->ComboBoxLogLevel->blockSignals(false);

    for(PLogMessage& message: LogManager::get()->GetLogBuffer())
    {
        AddLogEntry(message);
    }

    LogManager::get()->RegisterLogManagerCallback(TrapShackRGBLogConsolePageLogManagerCallback, this);
}

TrapShackRGBLogConsolePage::~TrapShackRGBLogConsolePage()
{
    LogManager::get()->UnregisterLogManagerCallback(TrapShackRGBLogConsolePageLogManagerCallback, this);
    delete ui;
}

void TrapShackRGBLogConsolePage::AddLogEntry(PLogMessage message)
{
    unsigned int current_level = LogManager::get()->GetLogLevel();
    unsigned int message_level = message->level;

    if(message_level <= current_level && message_level != LL_DIALOG)
    {
        ui->TextEditLog->append(QString::asprintf("[%-7s] %s", LogManager::LOG_CODES[message_level], message->text.c_str()));
    }
}

void TrapShackRGBLogConsolePage::on_ComboBoxLogLevel_currentIndexChanged(int index)
{
    LogManager::get()->SetLogLevel(index);
}

void TrapShackRGBLogConsolePage::on_ButtonClear_clicked()
{
    LogManager::get()->ClearLogBuffer();
    ui->TextEditLog->clear();
}

void TrapShackRGBLogConsolePage::changeEvent(QEvent *event)
{
    if(event->type() == QEvent::LanguageChange)
    {
        ui->retranslateUi(this);
    }
}
