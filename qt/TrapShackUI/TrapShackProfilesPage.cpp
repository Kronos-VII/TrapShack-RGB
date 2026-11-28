/*---------------------------------------------------------*\
| TrapShackProfilesPage.cpp                                 |
|                                                           |
|   Save looks and switch between them in one click         |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackProfilesPage.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

static QLabel* MakePill(const QString& text, bool accent, QWidget* parent)
{
    QLabel* pill  = new QLabel(text, parent);
    QColor  color = accent ? TrapShackTheme::Get()->Accent() : TrapShackTheme::TextSecondary();

    pill->setStyleSheet(QString("QLabel { background: rgba(%1, %2, %3, 0.16); color: %4; border-radius: 9px;"
                                " padding: 2px 9px; font-size: 11px; font-weight: 600; }")
                        .arg(color.red()).arg(color.green()).arg(color.blue())
                        .arg(accent ? TrapShackTheme::Get()->AccentHover().name() : TrapShackTheme::TextSecondary().name()));

    return(pill);
}

TrapShackProfilesPage::TrapShackProfilesPage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;

    QVBoxLayout* body = TrapShackUi::MakeScrollPage(this);

    TrapShackUi::MakePageHeader(body, "Profiles",
        "Save a look and switch to it in one click. Whatever you apply last is what your PC shows at startup.");

    /*-----------------------------------------------------*\
    | Save card                                             |
    \*-----------------------------------------------------*/
    QFrame*         save_card   = TrapShackUi::MakeCard(this);
    QVBoxLayout*    save_layout = new QVBoxLayout(save_card);

    save_layout->setContentsMargins(24, 22, 24, 22);
    save_layout->setSpacing(12);

    save_layout->addWidget(TrapShackUi::MakeSectionLabel("Save current look", save_card));

    QHBoxLayout*    save_row    = new QHBoxLayout();
    QPushButton*    save_button = new QPushButton("Save", save_card);

    name_edit = new QLineEdit(save_card);
    name_edit->setPlaceholderText("Name this look, for example Gaming or Night");
    name_edit->setMaxLength(48);

    TrapShackUi::SetVariant(save_button, "primary");
    save_button->setCursor(Qt::PointingHandCursor);
    save_button->setMinimumWidth(110);

    connect(save_button, &QPushButton::clicked,      this, &TrapShackProfilesPage::onSaveClicked);
    connect(name_edit,   &QLineEdit::returnPressed,  this, &TrapShackProfilesPage::onSaveClicked);

    save_row->setSpacing(12);
    save_row->addWidget(name_edit, 1);
    save_row->addWidget(save_button);
    save_layout->addLayout(save_row);

    error_label = TrapShackUi::MakeLabel("", "Hint", save_card);
    error_label->setStyleSheet(QString("color: %1;").arg(TrapShackTheme::Warning().name()));
    error_label->setVisible(false);
    save_layout->addWidget(error_label);

    body->addWidget(save_card);

    /*-----------------------------------------------------*\
    | Saved looks                                           |
    \*-----------------------------------------------------*/
    QFrame*         list_card   = TrapShackUi::MakeCard(this);
    QVBoxLayout*    list_outer  = new QVBoxLayout(list_card);

    list_outer->setContentsMargins(24, 22, 24, 14);
    list_outer->setSpacing(6);
    list_outer->addWidget(TrapShackUi::MakeSectionLabel("Saved looks", list_card));

    list_host   = new QWidget(list_card);
    list_layout = new QVBoxLayout(list_host);
    list_layout->setContentsMargins(0, 4, 0, 0);
    list_layout->setSpacing(0);
    list_outer->addWidget(list_host);

    empty_label = TrapShackUi::MakeLabel("No saved looks yet. Set up your lighting, give it a name above and press Save.", "CardText", list_card);
    empty_label->setWordWrap(true);
    empty_label->setContentsMargins(0, 8, 0, 10);
    list_outer->addWidget(empty_label);

    body->addWidget(list_card);
    body->addStretch(1);

    connect(window, &TrapShackWindow::ProfilesChanged, this, &TrapShackProfilesPage::RebuildList);
    connect(TrapShackTheme::Get(), &TrapShackTheme::AccentChanged, this, &TrapShackProfilesPage::RebuildList);

    RebuildList();
}

QWidget* TrapShackProfilesPage::BuildRow(const QString& name, bool active, bool at_startup)
{
    QWidget*        row     = new QWidget(list_host);
    QHBoxLayout*    layout  = new QHBoxLayout(row);

    layout->setContentsMargins(0, 12, 0, 12);
    layout->setSpacing(10);

    QLabel* title = TrapShackUi::MakeLabel(name, "CardTitle", row);
    layout->addWidget(title);

    if(active)
    {
        layout->addWidget(MakePill("On now", true, row));
    }

    if(at_startup)
    {
        layout->addWidget(MakePill("At startup", false, row));
    }

    layout->addStretch(1);

    QPushButton* apply  = new QPushButton(active ? "Applied" : "Apply", row);
    QPushButton* remove = new QPushButton("Delete", row);

    apply->setCursor(Qt::PointingHandCursor);
    remove->setCursor(Qt::PointingHandCursor);
    apply->setMinimumWidth(96);

    TrapShackUi::SetVariant(apply,  active ? "ghost" : "primary");
    TrapShackUi::SetVariant(remove, "danger");

    std::string profile = name.toStdString();

    connect(apply, &QPushButton::clicked, this, [this, profile]()
    {
        window->ApplyProfile(profile);
    });

    connect(remove, &QPushButton::clicked, this, [this, profile, name]()
    {
        QMessageBox::StandardButton reply = QMessageBox::question(this, "Delete profile",
            QString("Delete \"%1\"? This can't be undone.").arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

        if(reply == QMessageBox::Yes)
        {
            window->DeleteProfile(profile);
        }
    });

    layout->addWidget(apply);
    layout->addWidget(remove);

    return(row);
}

void TrapShackProfilesPage::RebuildList()
{
    QLayoutItem* item;

    while((item = list_layout->takeAt(0)) != nullptr)
    {
        if(item->widget() != nullptr)
        {
            /*---------------------------------------------*            | deleteLater: this can run from a row's own    |
            | button click                                  |
            \*---------------------------------------------*/
            item->widget()->hide();
            item->widget()->deleteLater();
        }

        delete item;
    }

    std::vector<std::string>    profiles    = window->UserProfiles();
    std::string                 active      = window->ActiveProfile();
    std::string                 startup     = window->StartupProfile();

    for(std::size_t index = 0; index < profiles.size(); index++)
    {
        if(index > 0)
        {
            list_layout->addWidget(TrapShackUi::MakeDivider(list_host));
        }

        list_layout->addWidget(BuildRow(QString::fromStdString(profiles[index]), profiles[index] == active, profiles[index] == startup));
    }

    empty_label->setVisible(profiles.empty());
}

void TrapShackProfilesPage::onSaveClicked()
{
    QString error;
    QString name = name_edit->text().trimmed();

    if(window->SaveCurrentAsProfile(name.toStdString(), &error))
    {
        name_edit->clear();
        error_label->setVisible(false);
    }
    else
    {
        error_label->setText(error);
        error_label->setVisible(true);
    }
}
