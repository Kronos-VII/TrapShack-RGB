/*---------------------------------------------------------*\
| TrapShackHardwareArt.h                                    |
|                                                           |
|   A realistic picture of one part (fans, cooler, screen,  |
|   motherboard...), rendered offline (artrender/) with its |
|   lights in layers, and lit here in your real lighting    |
|   effect by adding the layers up in its colours. It only  |
|   redraws while the effect moves and it is on screen.     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackArtCompose.h"
#include "TrapShackPaintedItem.h"

#include <QColor>
#include <QImage>
#include <QMatrix4x4>
#include <QPolygonF>
#include <QSize>
#include <memory>

class TrapShackHardwareArtItem : public TrapShackPaintedItem
{
    Q_OBJECT
    /* fans, cooler, pump, panel, pc, board, ram, gpu, hub, strip, keyboard or mouse */
    Q_PROPERTY(QString model     READ Model WRITE SetModel NOTIFY ModelChanged)
    Q_PROPERTY(qreal  aspect     READ Aspect               NOTIFY ModelChanged)
    Q_PROPERTY(int    effect     MEMBER effect     NOTIFY Changed)
    Q_PROPERTY(QColor color      MEMBER color      NOTIFY Changed)
    Q_PROPERTY(QColor second     MEMBER second     NOTIFY Changed)      /* transparent: none */
    Q_PROPERTY(bool   reverse    MEMBER reverse    NOTIFY Changed)
    Q_PROPERTY(int    brightness MEMBER brightness NOTIFY Changed)
    Q_PROPERTY(int    speed      MEMBER speed      NOTIFY Changed)
    Q_PROPERTY(bool   animate    MEMBER animate    NOTIFY Changed)
    Q_PROPERTY(qreal  rounded    MEMBER rounded    NOTIFY Changed)

public:
    explicit TrapShackHardwareArtItem(QQuickItem* parent = nullptr);

    void                paint(QPainter* painter) override;

    /*-----------------------------------------------------*\
    | Fits something width x height, drawn at this item's   |
    | corner, onto the part's own screen                    |
    \*-----------------------------------------------------*/
    Q_INVOKABLE QMatrix4x4 screenMatrix(qreal width, qreal height, qreal item_width, qreal item_height) const;

signals:
    void                Changed();
    void                ModelChanged();

private:
    using LayersPtr = std::shared_ptr<const TrapShackArtCompose::Layers>;

    QString             Model() const   { return(model); }
    qreal               Aspect() const  { return(aspect); }
    void                SetModel(const QString& name);
    void                UpdateTimer();
    void                Prepare(const QSize& size);
    void                Light();
    QRectF              Area(qreal width, qreal height) const;

    QString             model;
    qreal               aspect      = 1.6;
    QPolygonF           screen;             /* its corners, as parts of the picture */
    QList<QPolygonF>    hubs;               /* for each fan with a logo: its middle, right and top */
    qreal               rounded     = 0.0;  /* above 0 the picture fills its place, with corners this round */
    int                 effect      = 0;
    QColor              color       = QColor(255, 0, 0);
    QColor              second      = Qt::transparent;
    bool                reverse     = false;
    int                 brightness  = 100;
    int                 speed       = 50;
    bool                animate     = true;

    QMetaObject::Connection beat;           /* there while the light moves */
    QSize               wanted;             /* the size being read, off the interface's thread */
    LayersPtr           layers;
    QImage              frame;
    bool                stale       = true; /* the frame no longer shows the light as it is */
};
