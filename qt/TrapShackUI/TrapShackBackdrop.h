/*---------------------------------------------------------*\
| TrapShackBackdrop.h                                       |
|                                                           |
|   What the whole interface sits on: black with thin smoke |
|   drifting over it, as seen through dark glass, and       |
|   ribbons of the accent colour flowing through the foot   |
|   of the side bar and the corners. Painted once at half   |
|   size and kept; a new colour or window size paints it    |
|   again, at most a few times a second                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QImage>
#include <QQuickPaintedItem>
#include <QTimer>
#include <memory>

class TrapShackBackdropItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QColor ground  MEMBER ground  NOTIFY Changed)
    Q_PROPERTY(QColor side    MEMBER side    NOTIFY Changed)
    Q_PROPERTY(QColor accent  MEMBER accent  NOTIFY Changed)
    Q_PROPERTY(QColor accent2 MEMBER accent2 NOTIFY Changed)
    Q_PROPERTY(qreal  sideWidth MEMBER sideWidth NOTIFY Changed)

public:
    explicit TrapShackBackdropItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

    struct Haze;                                /* the smoke at one size */
    struct Scene                                /* everything the picture is made from */
    {
        QSizeF          size;
        QColor          ground, side, accent, accent2;
        qreal           side_width = 0.0;
        std::shared_ptr<const Haze> haze;       /* made with the picture when the size is new */
    };

signals:
    void                Changed();

protected:
    void                geometryChange(const QRectF& now, const QRectF& before) override;

private:
    Scene               Now() const;
    void                Redraw();

    QColor              ground    = QColor(0x0D, 0x0E, 0x11);
    QColor              side      = QColor(0x10, 0x11, 0x15);
    QColor              accent    = QColor(0xEF, 0x17, 0x30);
    QColor              accent2   = QColor(0xEF, 0x17, 0x30);
    qreal               sideWidth = 0.0;
    QTimer              later;
    QImage              picture;                /* the last one finished, and what it was made from */
    Scene               shown;
    bool                drawing   = false;
    bool                again     = false;      /* something changed while one was being drawn */
};
