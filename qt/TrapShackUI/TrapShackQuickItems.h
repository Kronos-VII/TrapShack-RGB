/*---------------------------------------------------------*\
| TrapShackQuickItems.h                                     |
|                                                           |
|   Painted items for the Qt Quick interface. They draw     |
|   with QPainter, so they look the same whether the app    |
|   renders on the graphics card or in software.            |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QVector>
#include <QElapsedTimer>

/*---------------------------------------------------------*\
| A fan whose blades turn at a speed that follows its RPM.  |
| Painted (not a rotated shape) so it clips correctly on    |
| every renderer, and only ticks while it's moving          |
\*---------------------------------------------------------*/
class TrapShackFanItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(qreal  rpm    MEMBER rpm    NOTIFY Changed)
    Q_PROPERTY(QColor color  MEMBER color  NOTIFY Changed)
    Q_PROPERTY(int    blades MEMBER blades NOTIFY Changed)

public:
    explicit TrapShackFanItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    void                UpdateTimer();
    void                Tick();

    qreal               rpm     = 0.0;
    QColor              color   = QColor(255, 42, 61);
    int                 blades  = 7;
    qreal               angle   = 0.0;
    QTimer              timer;
    QElapsedTimer       clock;
};

/*---------------------------------------------------------*\
| An effect as an RGB fan shows it: a ring of light         |
\*---------------------------------------------------------*/
class TrapShackEffectSwatchItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(int    effect     MEMBER effect     NOTIFY Changed)
    Q_PROPERTY(QColor color      MEMBER color      NOTIFY Changed)
    Q_PROPERTY(int    brightness MEMBER brightness NOTIFY Changed)
    Q_PROPERTY(int    speed      MEMBER speed      NOTIFY Changed)
    Q_PROPERTY(bool   animate    MEMBER animate    NOTIFY Changed)
    Q_PROPERTY(qreal  gap        MEMBER gap        NOTIFY Changed)
    Q_PROPERTY(qreal  inner      MEMBER inner      NOTIFY Changed)
    Q_PROPERTY(qreal  inset      MEMBER inset      NOTIFY Changed)
    Q_PROPERTY(bool   glow       MEMBER glow       NOTIFY Changed)

public:
    explicit TrapShackEffectSwatchItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    void                UpdateTimer();
    QVector<QColor>     Samples(double t) const;

    int                 effect      = 0;
    QColor              color       = QColor(255, 42, 61);
    int                 brightness  = 100;
    int                 speed       = 50;
    bool                animate     = false;
    qreal               gap         = 0.0;      /* degrees left open at the bottom */
    qreal               inner       = 0.76;     /* inner radius / outer radius     */
    qreal               inset       = 0.10;     /* room left for the glow          */
    bool                glow        = false;
    QTimer              timer;
};

/*---------------------------------------------------------*\
| Registers the items and loads the bundled fonts           |
\*---------------------------------------------------------*/
namespace TrapShackQuick
{
    void                Register();
}

/*---------------------------------------------------------*\
| Put inside a Shape. When Qt draws without the graphics    |
| card, a Shape that is scrolled completely out of view is  |
| drawn anyway, over whatever is there (the bottom dock):   |
| an empty clip area counts as none. This hides it.         |
\*---------------------------------------------------------*/
class TrapShackShapeClipItem : public QQuickItem
{
    Q_OBJECT

protected:
    void                itemChange(ItemChange change, const ItemChangeData& data) override;

private:
    void                Update();

    QMetaObject::Connection before_drawing;
};

