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
#include <QImage>
#include <QTimer>
#include <QVector>
#include <QElapsedTimer>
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
| A clean picture of an effect: a glossy orb or a light bar |
\*---------------------------------------------------------*/
class TrapShackEffectSwatchItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(int    effect     MEMBER effect     NOTIFY Changed)
    Q_PROPERTY(QColor color      MEMBER color      NOTIFY Changed)
    Q_PROPERTY(int    brightness MEMBER brightness NOTIFY Changed)
    Q_PROPERTY(int    speed      MEMBER speed      NOTIFY Changed)
    Q_PROPERTY(bool   animate    MEMBER animate    NOTIFY Changed)
    Q_PROPERTY(bool   orb        MEMBER orb        NOTIFY Changed)
    Q_PROPERTY(bool   ring       MEMBER ring       NOTIFY Changed)
    Q_PROPERTY(qreal  gap        MEMBER gap        NOTIFY Changed)
    Q_PROPERTY(qreal  inner      MEMBER inner      NOTIFY Changed)
    Q_PROPERTY(qreal  inset      MEMBER inset      NOTIFY Changed)
    Q_PROPERTY(bool   glow       MEMBER glow       NOTIFY Changed)
    Q_PROPERTY(qreal  corner     MEMBER corner     NOTIFY Changed)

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
    bool                orb         = true;
    bool                ring        = false;
    qreal               gap         = 0.0;      /* ring: degrees left open at the bottom */
    qreal               inner       = 0.76;     /* ring: inner radius / outer radius     */
    qreal               inset       = 0.10;     /* ring: room left for the glow          */
    bool                glow        = false;
    qreal               corner      = 12.0;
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

/*---------------------------------------------------------*| The logo, drawn in the accent colour                      |
\*---------------------------------------------------------*/
class TrapShackTintedImageItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QString source MEMBER source NOTIFY Changed)
    Q_PROPERTY(QColor  tint   MEMBER tint   NOTIFY Changed)

public:
    explicit TrapShackTintedImageItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    QString             source;
    QColor              tint = QColor(227, 23, 30);

    /* The logo at the size it's drawn, and its colours split once into
       hue-free parts, so recolouring for a new accent is quick enough to
       follow a flowing accent */
    QImage              base;
    QString             base_source;
    QSize               base_size;
    QVector<float>      base_sat;
    QVector<float>      base_val;
    QImage              tinted;
    QColor              tinted_for;
};
