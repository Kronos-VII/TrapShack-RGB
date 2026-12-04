/*---------------------------------------------------------*\
| TrapShackUpdateDialog.cpp                                 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackUpdateDialog.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "LogManager.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>
#include <thread>

TrapShackUpdateDialog::TrapShackUpdateDialog(const TrapShackUpdater::Release& update, QWidget* parent) :
    QDialog(parent),
    release(update)
{
    setWindowTitle("Update available");
    setObjectName("UpdateDialog");
    setModal(true);
    setMinimumWidth(560);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 26, 28, 22);
    layout->setSpacing(0);

    /*-----------------------------------------------------*\
    | Header: logo, headline, versions                      |
    \*-----------------------------------------------------*/
    QHBoxLayout* header = new QHBoxLayout();
    header->setSpacing(16);

    QLabel* logo = new QLabel(this);
    logo->setFixedSize(56, 56);
    logo->setPixmap(TrapShackUi::LoadLogo(56, devicePixelRatioF(), false));

    QVBoxLayout* titles = new QVBoxLayout();
    titles->setSpacing(4);

    QLabel* headline = TrapShackUi::MakeLabel("A new version is ready", "DialogTitle", this);
    QString current  = TrapShackUpdater::CurrentVersion();
    QLabel* versions = TrapShackUi::MakeLabel(QString("TrapShack RGB %1  ·  you have %2")
                                                  .arg(release.version, current == "0" ? QString("a development build") : current), "CardText", this);

    titles->addStretch(1);
    titles->addWidget(headline);
    titles->addWidget(versions);
    titles->addStretch(1);

    header->addWidget(logo);
    header->addLayout(titles, 1);
    layout->addLayout(header);
    layout->addSpacing(20);

    /*-----------------------------------------------------*\
    | What's new (the release notes, markdown)              |
    \*-----------------------------------------------------*/
    layout->addWidget(TrapShackUi::MakeCardHeading("What's new", this));
    layout->addSpacing(8);

    QTextBrowser* notes = new QTextBrowser(this);
    notes->setObjectName("ReleaseNotes");
    notes->setOpenExternalLinks(true);
    notes->setMarkdown(release.notes.trimmed().isEmpty() ? QString("Improvements and fixes.") : release.notes);
    notes->setMinimumHeight(120);
    notes->setMaximumHeight(240);
    layout->addWidget(notes);
    layout->addSpacing(16);

    /*-----------------------------------------------------*\
    | Progress (shown once installing starts)               |
    \*-----------------------------------------------------*/
    progress = new QProgressBar(this);
    progress->setObjectName("UpdateProgress");
    progress->setRange(0, 100);
    progress->setTextVisible(false);
    progress->setFixedHeight(8);
    progress->setVisible(false);

    status = TrapShackUi::MakeLabel("Takes about a minute. Your lighting, fans and settings stay as they are.", "Hint", this);
    status->setWordWrap(true);

    layout->addWidget(progress);
    layout->addSpacing(8);
    layout->addWidget(status);
    layout->addSpacing(20);

    /*-----------------------------------------------------*\
    | Buttons                                               |
    \*-----------------------------------------------------*/
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(10);

    skip    = new QPushButton("Skip this version", this);
    later   = new QPushButton("Later", this);
    install = new QPushButton("Update now", this);

    TrapShackUi::SetVariant(skip,    "ghost");
    TrapShackUi::SetVariant(later,   "ghost");
    TrapShackUi::SetVariant(install, "primary");

    for(QPushButton* button : { skip, later, install })
    {
        button->setCursor(Qt::PointingHandCursor);
    }

    install->setDefault(true);

    buttons->addWidget(skip);
    buttons->addStretch(1);
    buttons->addWidget(later);
    buttons->addWidget(install);
    layout->addLayout(buttons);

    connect(skip, &QPushButton::clicked, this, [this]()
    {
        TrapShackTheme::Settings()->setValue("updates/skipped", release.version);
        reject();
    });
    connect(later,   &QPushButton::clicked, this, &QDialog::reject);
    connect(install, &QPushButton::clicked, this, [this]() { Start(); });
}

void TrapShackUpdateDialog::StartNow()
{
    QTimer::singleShot(0, this, [this]() { Start(); });
}

void TrapShackUpdateDialog::SetBusy(bool now_busy)
{
    busy = now_busy;
    skip->setEnabled(!busy);
    later->setEnabled(!busy);
    install->setEnabled(!busy);
}

void TrapShackUpdateDialog::Failed(const QString& message)
{
    SetBusy(false);
    progress->setVisible(false);
    install->setText("Try again");
    status->setText(message);
}

void TrapShackUpdateDialog::Start()
{
    if(busy)
    {
        return;
    }

    SetBusy(true);
    progress->setValue(0);
    progress->setVisible(true);

    double total_mb = release.size / (1024.0 * 1024.0);
    status->setText("Downloading...");

    QString             path = QDir(QDir::tempPath()).filePath(QString("TrapShack-RGB-Setup-%1.exe").arg(release.version));
    QPointer<TrapShackUpdateDialog> self(this);
    TrapShackUpdater::Release       copy = release;

    std::thread([self, copy, path, total_mb]()
    {
        QString error;
        bool    ok = TrapShackUpdater::Download(copy, path, [self, total_mb](int percent)
        {
            QMetaObject::invokeMethod(qApp, [self, percent, total_mb]()
            {
                if(!self) return;
                self->progress->setValue(percent);
                self->status->setText(total_mb > 0.1
                    ? QString("Downloading...  %1%  ·  %2 of %3 MB").arg(percent).arg(total_mb * percent / 100.0, 0, 'f', 1).arg(total_mb, 0, 'f', 1)
                    : QString("Downloading...  %1%").arg(percent));
            }, Qt::QueuedConnection);
        }, error);

        QMetaObject::invokeMethod(qApp, [self, ok, path, error]()
        {
            if(!self) return;

            if(!ok)
            {
                self->Failed(QString("The download didn't finish (%1). Check your internet connection and try again.").arg(error));
                return;
            }

            self->progress->setValue(100);
            self->status->setText("Installing. TrapShack RGB will close and open again on its own in a moment.");

            if(!TrapShackUpdater::RunInstaller(path))
            {
                self->Failed("The installer couldn't start. Windows may have blocked it: allow it and try again.");
                return;
            }

            LOG_INFO("[TrapShack] Installing update %s", path.toStdString().c_str());

            /*---------------------------------------------*\
            | The installer closes the app anyway; leave so |
            | it doesn't have to wait                       |
            \*---------------------------------------------*/
            QTimer::singleShot(1500, qApp, &QCoreApplication::quit);
        }, Qt::QueuedConnection);
    }).detach();
}
