/*---------------------------------------------------------*\
| TrapShackRGBDynamicSettingsWidget.h                       |
|                                                           |
|   Widget for one dynamic settings list entry              |
|                                                           |
|   Adam Honse <calcprogrammer1@gmail.com>      16 Apr 2026 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once
#include <QEvent>
#include <QLabel>
#include <QHBoxLayout>
#include <QWidget>
#include <nlohmann/json.hpp>

/*---------------------------------------------------------*\
| Callback Type                                             |
\*---------------------------------------------------------*/
typedef void (*TrapShackRGBDynamicSettingsCallback)(void*, std::string, nlohmann::json);

class TrapShackRGBDynamicSettingsWidget : public QWidget
{
    Q_OBJECT
public:
    TrapShackRGBDynamicSettingsWidget(std::string key, nlohmann::json& schema, nlohmann::json& settings, QWidget* parent = nullptr);
    ~TrapShackRGBDynamicSettingsWidget();

    void ProfileListUpdated();

    void SetCallback(TrapShackRGBDynamicSettingsCallback callback, void* callback_arg);
    void OnSettingChanged();

private:
    std::string                     description;
    std::string                     key;
    std::string                     title;
    std::string                     type;
    bool                            is_enum;

    QHBoxLayout*                    layout;
    QWidget*                        left_widget;
    QWidget*                        right_widget;

    TrapShackRGBDynamicSettingsCallback  callback;
    void*                           callback_arg;

    void UpdateLabels();

private slots:
    void changeEvent(QEvent *event);

public:
    static void NestedCallback(void* this_ptr, std::string key, nlohmann::json settings);
};
