/*---------------------------------------------------------*\
| TrapShackScreens.h                                        |
|                                                           |
|   What the Screens page sees as "screens": the coolers    |
|   and screens the service runs, and the actions on them.  |
|   Talks to the service on a worker thread, so the window  |
|   never waits; previews come from the "screens" image     |
|   provider and are exactly what the panel will show.      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QImage>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QQuickImageProvider>
#include <QRectF>
#include <QSet>
#include <QVariantList>

#include "TrapShackScreenFaces.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

class TrapShackScreens : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QJSValue     coolers   READ CoolersScript NOTIFY changed)
    Q_PROPERTY(bool         reachable READ Reachable NOTIFY changed)
    Q_PROPERTY(QVariantList faces     READ Faces     CONSTANT)
    Q_PROPERTY(QVariantList backgrounds READ Backgrounds CONSTANT)     /* { text, value }: behind a face or layout */
    Q_PROPERTY(QVariantList widgetKinds READ WidgetKinds CONSTANT)
    Q_PROPERTY(QVariantList saved     READ Saved     NOTIFY keptChanged)    /* layouts kept to start from: { title, widgets, back } */
    Q_PROPERTY(QVariantList recent    READ Recent    NOTIFY keptChanged)    /* pictures and GIFs used before, newest first: { path, url, name, gif } */
    Q_PROPERTY(bool         any       READ Any       NOTIFY changed)       /* a cooler or screen TrapShack runs is here */
    Q_PROPERTY(bool         cooling   READ Cooling   NOTIFY changed)       /* one of them cools: liquid, pump and fan readings */
    Q_PROPERTY(bool         monitor   READ Monitor   NOTIFY changed)       /* one of them is only a screen */
    Q_PROPERTY(int          asusSeconds READ AsusSeconds NOTIFY asusMoved)     /* ASUS is being asked for this long */
    Q_PROPERTY(int          preparing READ Preparing NOTIFY preparingChanged)   /* percent of the GIF being made ready; -1: none */
    Q_PROPERTY(int          revision  READ Revision  NOTIFY previewChanged)

public:
    explicit TrapShackScreens(QObject* parent = nullptr);
    ~TrapShackScreens();

    QVariantList        Coolers() const     { return(coolers); }
    void                SetEngine(class QJSEngine* now);    /* the one the interface runs on, before it reads anything */
    QJSValue            CoolersScript() const;          /* the same, made for the interface once per change */
    bool                Reachable() const   { return(reachable); }
    QString             AsusCheck() const   { return(asus_check); }     /* "asking", "answered", "silent" or empty: nobody asked */
    int                 AsusSeconds() const { return(asus_seconds); }
    void                AskAsus();
    bool                Any() const;
    bool                Cooling() const     { return(reachable ? Has(true) : cooled); }
    bool                Monitor() const     { return(Has(false)); }
    int                 Preparing() const   { return(preparing); }
    QVariantList        Faces() const;
    QVariantList        Backgrounds() const;
    QVariantList        WidgetKinds() const;
    QVariantList        Saved() const       { return(saved.toVariantList()); }
    QVariantList        Recent() const;
    int                 Revision() const    { return(revision); }

    /*-----------------------------------------------------*\
    | Previews: "face/<face>/<key>/<accent>/<cpu>/<gpu>/    |
    | <cpu load>/<gpu load>/<behind it>/...",               |
    | "over/..." (the same with nothing behind it),         |
    | "back/<behind it>/<key>/<accent>" (nothing on it),    |
    | "chosen/<key>/..." (the picture or GIF picked but not |
    | sent yet) and "shown/<key>/..." (what is on it now)   |
    \*-----------------------------------------------------*/
    QImage              Preview(const QString& id);

    Q_INVOKABLE void    refresh();
    Q_INVOKABLE bool    hasShown(const QString& key) const { return(shown.contains(key)); }   /* its picture has come from the service */
    Q_INVOKABLE void    setControl(const QString& key, bool on);
    Q_INVOKABLE void    pauseArmoury(const QString& key, bool on);
    Q_INVOKABLE void    showBuiltIn(const QString& key);
    /* How its screen sits and looks: turn (0/90/180/270), brightness (20-100), fahrenheit, clock12, back, off_with_pc */
    Q_INVOKABLE void    setScreen(const QString& key, const QVariantMap& changes);
    Q_INVOKABLE void    showFace(const QString& key, const QString& face, const QColor& accent);

    /*-----------------------------------------------------*\
    | A layout of the user's own (the face "custom"): the   |
    | layout as aio/layout.h describes it. What is drawn    |
    | here stays a draft, kept between runs, until shown    |
    \*-----------------------------------------------------*/
    Q_INVOKABLE QVariantList templates(const QString& key) const;
    Q_INVOKABLE QVariantMap  faceLayout(const QString& key, const QString& face) const;        /* a ready-made face as a layout, to change it */
    Q_INVOKABLE QVariantMap  layout(const QString& key) const;                                 /* the draft, or what the screen has */
    Q_INVOKABLE bool         saveTemplate(const QString& title, const QVariantMap& layout);    /* one with the same title is replaced */
    Q_INVOKABLE void         removeTemplate(int index);
    Q_INVOKABLE void         shareTemplate(int index);                                         /* asks where to, then writes it */
    Q_INVOKABLE QVariantMap  openTemplate();                                                   /* asks which, then as takeTemplate */
    bool                     writeTemplate(int index, const QString& file) const;
    QVariantMap              takeTemplate(const QString& file);                                /* { title, shape } of the one added, or empty; one that is there stays */
    Q_INVOKABLE void         drawLayout(const QString& key, const QVariantMap& layout);        /* in the preview only */
    Q_INVOKABLE void         keepLayout(const QString& key) const;                             /* the draft, for the next time */
    Q_INVOKABLE void         showLayout(const QString& key, const QColor& accent);
    Q_INVOKABLE bool         unsent(const QString& key) const;                                 /* the draft is not what the screen has */
    Q_INVOKABLE QVariantList widgetBoxes(const QString& key, const QVariantList& widgets) const;    /* { x, y, w, h }, thousandths, from the corner */
    Q_INVOKABLE QVariantMap  snap(const QString& key, const QVariantList& widgets, int index, double x, double y) const;   /* { x, y, guideX, guideY }; a guide below 0: none */
    Q_INVOKABLE QVariantMap  place(const QString& key, const QVariantMap& widget, int column, int row) const;              /* { x, y } of a usual spot */
    Q_INVOKABLE void         removeBehind(const QString& key);

    /*-----------------------------------------------------*\
    | Pictures and GIFs: pick (file dialog or a dropped     |
    | file), place it in the preview, then send. Whatever   |
    | its size or speed, it is made to fit the screen first |
    \*-----------------------------------------------------*/
    Q_INVOKABLE QString     browse(const QString& kind = QString());     /* "picture", "gif" or both */
    Q_INVOKABLE QVariantMap choose(const QString& key, const QString& file, bool behind);
    Q_INVOKABLE void        setBehind(const QString& key, bool behind);                 /* the layout goes over it, or it is on its own */
    Q_INVOKABLE void        setFit(const QString& key, const QString& fit);             /* "cover", "contain" or "blur": all of it, its own blur around it */
    Q_INVOKABLE void        setZoom(const QString& key, double zoom);                   /* 1 to 4 */
    Q_INVOKABLE void        move(const QString& key, double dx, double dy);             /* in screens */
    Q_INVOKABLE QRectF      placed(const QString& key) const;                           /* where it lies, in screens */
    Q_INVOKABLE void        send(const QString& key);
    Q_INVOKABLE void        forget(const QString& key);
    Q_INVOKABLE void        forgetRecent(const QString& path);

    /*-----------------------------------------------------*\
    | Faces follow the app's accent colour                  |
    \*-----------------------------------------------------*/
    Q_INVOKABLE void        followAccent(const QColor& accent);

    /*-----------------------------------------------------*\
    | Looks remember what each screen it runs shows, with   |
    | its background and brightness. The service keeps a    |
    | copy of a picture or GIF, "kept" is its name; it      |
    | stays until ForgetLook. A look that replaces another  |
    | goes on with its names: a copy that can't be made     |
    | leaves the one there was                              |
    \*-----------------------------------------------------*/
    QVariantList            ForLook(const QVariantList& replaced);
    void                    RestoreLook(const QVariantList& saved);
    /* Whether any screen that is here shows something else than its look holds. A picture is told from none, not from another */
    static bool             Differ(const QVariantList& saved, const QVariantList& coolers);
    void                    ForgetLook(const QVariantList& saved, const QVariantList& but_for = QVariantList());

signals:
    void                changed();
    void                previewChanged();
    void                keptChanged();
    void                preparingChanged();
    void                asusMoved();
    void                failed(QString why);

private:
    /* How a picture lies on a screen */
    struct Placing
    {
        QString     fit     = "cover";
        double      zoom    = 1.0;
        double      x       = 0.5;      /* 0: its left edge on the screen's, 1: its right edge */
        double      y       = 0.5;
    };

    struct Chosen
    {
        QString     file;
        bool        gif     = false;
        bool        behind  = false;    /* for behind the layout, not instead of it */
        QImage      first;              /* the first frame, as loaded */
        Placing     placing;
    };

    static QRectF       PlacedRect(QSize picture, QSize screen, const Placing& placing);
    static QImage       Placed(const QImage& picture, QSize screen, const Placing& placing);
    QByteArray          MakeClip(const QString& file, QSize screen, const Placing& placing, int frame_ms, QString& problem);
    void                SendAnimation(const QString& key, const Chosen& pick);
    void                Supersede(const QString& key, bool behind_layout);   /* something newer was chosen: the GIF being made for it is dropped */
    bool                Has(bool cools) const;

    void                Keep(const char* name, const QJsonArray& list);     /* saved or recent, for the next time */
    void                Queue(const QJsonObject& command);
    void                Run();
    void                Replied(const QJsonObject& request, const QJsonObject& reply);
    QJsonObject         Cooler(const QString& key) const;

    QVariantList            coolers;
    bool                    cooled = false;             /* one of them cooled when they were last read, also before this start */
    void                    Tell();                     /* coolers or reachable changed */
    mutable QJSValue        coolers_script;
    class QJSEngine*        engine = nullptr;           /* the interface's */
    bool                    reachable   = false;
    QString                 asus_check;
    int                     asus_seconds = 0;
    int                     revision    = 0;
    QMap<QString, Chosen>   chosen;
    QMap<QString, TrapShackScreenFaces::Past> pasts;    /* for the lines in the previews */
    struct Still
    {
        QString                         since;
        TrapShackScreenFaces::Values    values;
        TrapShackScreenFaces::Past      past;
    };
    QMap<QString, Still>    stills;             /* what the previews that stand still show */
    QMap<QString, QJsonObject> drafts;          /* layouts as edited here */
    QMap<QString, QImage>   behind;             /* first frame of what is behind one */
    QSet<QString>           asked_behind;
    QSet<QString>           bare;               /* previewed without it */
    QJsonArray              saved;
    QJsonArray              recent;
    QMap<QString, QImage>   shown;
    QMap<QString, int>      shown_frame;        /* which of its frames that is */
    QColor                  accent;

    std::mutex              mutex;
    std::condition_variable cv;
    std::deque<QJsonObject> queue;
    bool                    quitting    = false;
    std::thread             maker;              /* makes a GIF ready, one at a time */
    std::atomic<bool>       stop_making { false };
    int                     preparing   = -1;
    QString                 preparing_for;      /* the screen it is for; empty: no longer wanted */
    bool                    preparing_behind = false;
    bool                    list_queued = false;
    std::thread             worker;
};

class TrapShackScreenImages : public QQuickImageProvider
{
public:
    explicit TrapShackScreenImages(TrapShackScreens* screens);

    QImage  requestImage(const QString& id, QSize* size, const QSize& requested) override;

private:
    TrapShackScreens* screens;
};
