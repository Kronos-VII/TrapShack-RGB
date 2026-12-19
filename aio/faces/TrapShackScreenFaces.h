/*---------------------------------------------------------*\
| TrapShackScreenFaces.h                                    |
|                                                           |
|   Live faces for cooler and case screens, drawn natively  |
|   with QPainter. The screen player draws them for the     |
|   hardware; the app draws the same ones as previews.      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QDateTime>
#include <QImage>
#include <QJsonObject>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include "aio/frame.h"

namespace TrapShackScreenFaces
{
    /*-----------------------------------------------------*\
    | What a face can show; negative means "no reading"     |
    \*-----------------------------------------------------*/
    struct Values
    {
        double      cpu      = -1.0;
        double      gpu      = -1.0;
        double      cpu_load = -1.0;        /* percent */
        double      gpu_load = -1.0;
        double      coolant  = -1.0;
        int         pump_rpm = -1;
        int         fan_rpm  = -1;
        QDateTime   now;
        bool        fahrenheit = false;     /* how they are shown; the readings are always Celsius */
        bool        clock12    = false;
        QString     back;                   /* behind a face: "wave", "glow", "colour" or "black" */

        bool        operator==(const Values& other) const;    /* as shown: whole degrees, minutes */
    };

    QStringList     Names();                                    /* "custom", "temps", "cpu", "gpu", "cooler", "clock" */
    QString         Title(const QString& face);                 /* what the app calls it */

    QImage          Render(const QString& face, QSize size, bool round, QColor accent, const Values& values);

    /*-----------------------------------------------------*\
    | The face "custom": widgets placed by the user, over   |
    | the usual backdrop or (clear) over a picture. The     |
    | layout is as aio/layout.h describes it                |
    \*-----------------------------------------------------*/
    QImage          RenderLayout(const QJsonObject& layout, QSize size, bool round, QColor accent, const Values& values, bool clear);
    QRectF          WidgetBox(const QJsonObject& widget, QSize size, const Values& values);     /* in pixels; as wide for any reading */
    QVariantList    WidgetKinds();                              /* { kind, title, ring }: ring, also a bar or the bare number */
    QVariantList    Templates(QSize size);                      /* { title, widgets, back } to start from */

    /*-----------------------------------------------------*\
    | Between Qt images and the frames screens take, and    |
    | exactly what a panel shows for a frame (the same      |
    | bytes it is sent, back as a picture)                  |
    \*-----------------------------------------------------*/
    aio::Frame      ToFrame(const QImage& image);
    QImage          ToImage(const aio::Frame& frame);
    QImage          Shown(const aio::Frame& frame);
}
