/*---------------------------------------------------------*\
| TrapShackGamingView.h                                     |
|                                                           |
|   Temperatures while you play: a small window that is     |
|   drawn without the graphics card, reads every two seconds|
|   and draws only what changed. The app itself is put away |
|   while it is open.                                       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QJsonObject>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QToolButton;
class TrapShackFanClient;

class TrapShackGamingView : public QWidget
{
    Q_OBJECT

public:
    /* A line in the window. Without a value it is the name of a part */
    struct Row
    {
        QString name, value, high;
        QColor  tone, high_tone;

        bool operator==(const Row& other) const { return(name == other.name && value == other.value && high == other.high && tone == other.tone && high_tone == other.high_tone); }
    };

    explicit TrapShackGamingView(QWidget* parent = nullptr);

    /* What the fan engine says about every sensor, as the lines to show.
       small: only the temperatures that matter most */
    static QVector<Row> Rows(const QJsonObject& sensors, bool fahrenheit, bool small);

    void            Show(const QJsonObject& sensors);
    void            SetSmall(bool on);
    bool            IsSmall() const     { return(small); }

signals:
    void            Back();             /* to the whole app */
    void            Read();             /* another reading was asked for */

protected:
    void            paintEvent(QPaintEvent* event) override;
    void            mousePressEvent(QMouseEvent* event) override;
    void            mouseMoveEvent(QMouseEvent* event) override;
    void            mouseReleaseEvent(QMouseEvent* event) override;
    void            closeEvent(QCloseEvent* event) override;

private:
    QToolButton*    AddButton(ushort glyph, const QString& tip);
    void            SetOnTop(bool on);
    void            Ask(bool restart = false);
    void            Fit();
    void            KeepOnScreen();
    void            PaintRows(QPainter& painter) const;
    void            PaintSmall(QPainter& painter) const;

    TrapShackFanClient* client;
    QTimer              timer;
    QJsonObject         last;
    QVector<Row>        rows;
    QToolButton*        size_button;
    QToolButton*        pin_button;
    QToolButton*        restart_button;
    QToolButton*        back_button;
    QPoint              grip;
    bool                dragging    = false;
    bool                small       = false;
    bool                on_top      = true;
    bool                missing     = false;    /* the background service doesn't answer */
};
