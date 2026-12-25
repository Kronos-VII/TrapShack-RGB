/*---------------------------------------------------------*\
| TrapShackEyedropper.h                                     |
|                                                           |
|   Picks a colour from anywhere on the screens: a still of |
|   each is laid over it until a click takes the colour under|
|   the mouse. Escape or the right button gives up          |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QImage>
#include <QList>
#include <QObject>
#include <QWidget>

class TrapShackEyedropper : public QObject
{
    Q_OBJECT

public:
    explicit TrapShackEyedropper(QObject* parent) : QObject(parent) {}

    void                Start();

signals:
    void                Picked(QColor color);

private:
    class Still;

    void                Finish(const QColor& color);    /* not valid: nothing was picked */

    QList<QWidget*>     stills;
};

/*---------------------------------------------------------*\
| One screen as it was, under a cross, with what is under   |
| that enlarged beside it                                   |
\*---------------------------------------------------------*/
class TrapShackEyedropper::Still : public QWidget
{
public:
    Still(TrapShackEyedropper* owner, const QImage& picture);

    /* The colour at a place on it; places past an edge take that edge's */
    QColor              At(const QPointF& place) const;

protected:
    void                paintEvent(QPaintEvent* event) override;
    void                showEvent(QShowEvent* event) override;
    void                mouseMoveEvent(QMouseEvent* event) override;
    void                leaveEvent(QEvent* event) override;
    void                mousePressEvent(QMouseEvent* event) override;
    void                keyPressEvent(QKeyEvent* event) override;

private:
    QPoint              PixelAt(const QPointF& place) const;
    QRect               Glass() const;                      /* where the enlarged part shows */
    void                MoveTo(const QPoint& place);

    TrapShackEyedropper* owner;
    QImage              picture;
    QPoint              mouse = QPoint(-1, -1);             /* below 0: not on this screen */
};
