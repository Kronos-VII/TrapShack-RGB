/*---------------------------------------------------------*\
| TrapShackTheme.h                                          |
|                                                           |
|   Colours, fonts and the application style sheet for the  |
|   TrapShack RGB interface.  The accent colour can be      |
|   changed at runtime and everything restyles itself.      |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QImage>
#include <QFont>
#include <QObject>
#include <QString>
#include <QVector>

class QSettings;

struct TrapShackAccentPreset
{
    QString name;
    QColor  color;
};

class TrapShackTheme : public QObject
{
    Q_OBJECT

public:
    static TrapShackTheme*  Get();

    /*-----------------------------------------------------*\
    | Fixed palette                                         |
    \*-----------------------------------------------------*/
    static QColor           Window();           /* app background       */
    static QColor           Sidebar();          /* navigation rail      */
    static QColor           Surface();          /* cards                */
    static QColor           SurfaceRaised();    /* inputs, tiles        */
    static QColor           SurfaceHover();
    static QColor           Border();
    static QColor           TextPrimary();
    static QColor           TextSecondary();
    static QColor           TextMuted();
    static QColor           Success();
    static QColor           Warning();

    /*-----------------------------------------------------*\
    | Accent (user selectable)                              |
    \*-----------------------------------------------------*/
    QColor                  Accent() const;
    QColor                  AccentHover() const;
    QColor                  AccentPressed() const;
    QColor                  AccentSoft(int alpha = 38) const;
    QColor                  AccentText() const;  /* text drawn on accent */

    void                    SetAccent(const QColor& color);

    static QVector<TrapShackAccentPreset> Presets();
    static QColor           DefaultAccent();

    /* The logo in the accent colour: its red recoloured, its blacks,
       greys and whites kept. Cached per colour */
    static QImage           TintedLogo(const QString& path, const QColor& accent);

    /*-----------------------------------------------------*\
    | Fonts                                                 |
    \*-----------------------------------------------------*/
    static QString          UiFontFamily();
    static QString          DisplayFontFamily();   /* brand wordmark  */
    static QFont            UiFont(qreal point_size, int weight = 400);

    /*-----------------------------------------------------*\
    | Apply palette + style sheet to the whole application  |
    \*-----------------------------------------------------*/
    void                    ApplyToApplication();

    /*-----------------------------------------------------*\
    | Per-user interface settings (INI next to the profiles)|
    \*-----------------------------------------------------*/
    static QSettings*       Settings();

signals:
    void                    AccentChanged(const QColor& color);

private:
    TrapShackTheme();

    QString                 BuildStyleSheet() const;

    QColor                  accent;
    QString                 display_family;
    QString                 ui_family;
};
