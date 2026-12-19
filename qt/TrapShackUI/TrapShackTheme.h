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

    /*-----------------------------------------------------*\
    | "Match the app to my lighting": on unless turned off. |
    | The accent you picked stays saved underneath          |
    \*-----------------------------------------------------*/
    static bool             MatchLighting();
    static void             SetMatchLighting(bool on);

    /*-----------------------------------------------------*\
    | A colour bright enough to read as an accent on black  |
    \*-----------------------------------------------------*/
    static QColor           Readable(const QColor& color);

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
    | The style sheet only dresses the classic pages, and   |
    | redoing it takes a moment. With the new interface up  |
    | it waits until one of them is about to show, drawn in |
    | the colour the app shows then                         |
    \*-----------------------------------------------------*/
    void                    DressClassicPages(const QColor& shown);

    /*-----------------------------------------------------*\
    | Per-user interface settings (INI next to the profiles)|
    \*-----------------------------------------------------*/
    static QSettings*       Settings();

signals:
    void                    AccentChanged(const QColor& color);

private:
    TrapShackTheme();

    QString                 BuildStyleSheet() const;

    QColor                  accent;         /* yours, saved                  */
    QColor                  dressed;        /* what the classic pages wear   */
    bool                    lazy = false;   /* dressed only when shown       */
    QString                 display_family;
    QString                 ui_family;
};
