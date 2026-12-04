/*---------------------------------------------------------*\
| TrapShackProfilesPage.h                                   |
|                                                           |
|   Save looks and switch between them in one click         |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QWidget>
#include <QVariantList>

class QLabel;
class QLineEdit;
class QVBoxLayout;
class TrapShackWindow;

class TrapShackProfilesPage : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackProfilesPage(TrapShackWindow* window);

    /* The one-click looks (name, effect, color, brightness, speed) */
    static QVariantList QuickLooks();
    void                ApplyQuickLook(int index);

private slots:
    void                RebuildList();
    void                onSaveClicked();

private:
    QWidget*            BuildRow(const QString& name, bool active, bool at_startup);

    TrapShackWindow*    window;
    QLineEdit*          name_edit       = nullptr;
    QLabel*             error_label     = nullptr;
    QWidget*            list_host       = nullptr;
    QVBoxLayout*        list_layout     = nullptr;
    QLabel*             empty_label     = nullptr;
};
