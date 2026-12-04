/*---------------------------------------------------------*\
| TrapShackPcScene.h                                        |
|                                                           |
|   A drawn PC and desk for the Home page. The parts you    |
|   actually have light up with the live effect, which      |
|   flows across them like it does on the real hardware.    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QPainterPath>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QVector>
#include <QVariantList>

class TrapShackPcSceneItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(int     effect     MEMBER effect     NOTIFY Changed)
    Q_PROPERTY(QColor  color      MEMBER color      NOTIFY Changed)
    Q_PROPERTY(int     brightness MEMBER brightness NOTIFY Changed)
    Q_PROPERTY(int     speed      MEMBER speed      NOTIFY Changed)
    Q_PROPERTY(bool    lit        MEMBER lit        NOTIFY Changed)
    Q_PROPERTY(QStringList kinds  MEMBER kinds      NOTIFY Changed)   /* device kinds present */
    Q_PROPERTY(int     ramSticks  MEMBER ram_sticks NOTIFY Changed)
    Q_PROPERTY(int     caseFans   MEMBER case_fans  NOTIFY Changed)
    Q_PROPERTY(QString hoverPart  MEMBER hover_part NOTIFY Changed)

public:
    explicit TrapShackPcSceneItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

    /* The part under a point ("" if none) and its centre, for hover and clicks */
    Q_INVOKABLE QString partAt(qreal x, qreal y) const;
    Q_INVOKABLE QPointF partCentre(const QString& part) const;
    Q_INVOKABLE QString partLabel(const QString& part) const;

    /* Where the case fans sit, so real spinning rotors can go on top: [{x, y, r}] */
    Q_INVOKABLE QVariantList fanSpots() const;

signals:
    void                Changed();

private:
    struct Part
    {
        QString         id;         /* the device kind it stands for */
        QPainterPath    body;       /* the part itself */
        QPainterPath    light;      /* what glows */
        QPainterPath    caps;       /* keycaps: dark, lit around the edges */
        QPainterPath    glyphs;     /* key legends: lit */
        bool            present;
    };

    QVector<Part>       Layout(QRectF* case_rect, QRectF* desk_rect, QVector<QPointF>* fan_spots = nullptr, qreal* fan_radius = nullptr) const;
    void                UpdateTimer();
    bool                Has(const QString& kind) const { return(kinds.contains(kind)); }

    int                 effect      = 0;
    QColor              color       = QColor(255, 0, 0);
    int                 brightness  = 100;
    int                 speed       = 50;
    bool                lit         = true;
    QStringList         kinds;
    int                 ram_sticks  = 2;
    int                 case_fans   = 3;
    QString             hover_part;
    QTimer              timer;
};
