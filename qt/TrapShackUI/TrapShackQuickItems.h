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
#include <QVariantAnimation>

/*---------------------------------------------------------*\
| The backdrop: near-black with soft glows in a colour,     |
| eased whenever the colour changes                         |
\*---------------------------------------------------------*/
class TrapShackAmbientItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QColor glow READ Glow WRITE SetGlow NOTIFY GlowChanged)

public:
    explicit TrapShackAmbientItem(QQuickItem* parent = nullptr);

    QColor              Glow() const { return(target); }
    void                SetGlow(const QColor& color);
    void                paint(QPainter* painter) override;

signals:
    void                GlowChanged();

private:
    QColor              from;
    QColor              target;
    QColor              current;
    QVariantAnimation*  fade;
};

/*---------------------------------------------------------*\
| A live effect preview (same maths the devices use)        |
\*---------------------------------------------------------*/
class TrapShackEffectItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(int    effect     MEMBER effect     NOTIFY Changed)
    Q_PROPERTY(QColor color      MEMBER color      NOTIFY Changed)
    Q_PROPERTY(int    brightness MEMBER brightness NOTIFY Changed)
    Q_PROPERTY(int    speed      MEMBER speed      NOTIFY Changed)
    Q_PROPERTY(qreal  radius     MEMBER radius     NOTIFY Changed)
    Q_PROPERTY(bool   animate    MEMBER animate    NOTIFY Changed)

public:
    explicit TrapShackEffectItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    void                UpdateTimer();

    int                 effect      = 0;
    QColor              color       = QColor(255, 0, 0);
    int                 brightness  = 100;
    int                 speed       = 50;
    qreal               radius      = 16.0;
    bool                animate     = true;
    QTimer              timer;
};

/*---------------------------------------------------------*\
| Registers the items and loads the bundled fonts           |
\*---------------------------------------------------------*/
namespace TrapShackQuick
{
    void                Register();
}
