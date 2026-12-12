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
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QQuickImageProvider>
#include <QVariantList>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

class TrapShackScreens : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList coolers   READ Coolers   NOTIFY changed)
    Q_PROPERTY(bool         reachable READ Reachable NOTIFY changed)
    Q_PROPERTY(QVariantList faces     READ Faces     CONSTANT)
    Q_PROPERTY(int          revision  READ Revision  NOTIFY previewChanged)

public:
    explicit TrapShackScreens(QObject* parent = nullptr);
    ~TrapShackScreens();

    QVariantList        Coolers() const     { return(coolers); }
    bool                Reachable() const   { return(reachable); }
    QVariantList        Faces() const;
    int                 Revision() const    { return(revision); }

    /*-----------------------------------------------------*\
    | Previews: "face/<face>/<key>/<accent>/<cpu>/<gpu>/..."|
    | "chosen/<key>/..." (the picture or GIF picked but not |
    | sent yet) and "shown/<key>/..." (what is on it now)   |
    \*-----------------------------------------------------*/
    QImage              Preview(const QString& id);

    Q_INVOKABLE void    refresh();
    Q_INVOKABLE void    setControl(const QString& key, bool on);
    Q_INVOKABLE void    pauseArmoury(const QString& key, bool on);
    Q_INVOKABLE void    showBuiltIn(const QString& key);
    /* How its screen sits and looks: turn (0/90/180/270), brightness (20-100), fahrenheit, clock12 */
    Q_INVOKABLE void    setScreen(const QString& key, const QVariantMap& changes);
    Q_INVOKABLE void    showFace(const QString& key, const QString& face, const QColor& accent);

    /*-----------------------------------------------------*\
    | Pictures and GIFs: pick (file dialog or a dropped     |
    | file), see the preview, then send                     |
    \*-----------------------------------------------------*/
    Q_INVOKABLE QString     browse();
    Q_INVOKABLE QVariantMap choose(const QString& key, const QString& file);
    Q_INVOKABLE void        setFit(const QString& key, const QString& fit);
    Q_INVOKABLE void        send(const QString& key);
    Q_INVOKABLE void        forget(const QString& key);

    /*-----------------------------------------------------*\
    | Faces follow the app's accent colour                  |
    \*-----------------------------------------------------*/
    Q_INVOKABLE void        followAccent(const QColor& accent);

    /*-----------------------------------------------------*\
    | Looks remember each screen it runs: the built-in      |
    | animation or a live face. A picture or GIF stays as   |
    | it is (the Look would have to carry the file)         |
    \*-----------------------------------------------------*/
    QVariantList            ForLook() const;
    void                    RestoreLook(const QVariantList& saved);

signals:
    void                changed();
    void                previewChanged();
    void                toast(QString text);

private:
    struct Chosen
    {
        QString     file;
        bool        gif     = false;
        QImage      first;              /* the first frame, as loaded */
        QString     fit     = "cover";
        int         frames  = 1;
        qint64      bytes   = 0;
    };

    void                Queue(const QJsonObject& command);
    void                Run();
    void                Replied(const QJsonObject& request, const QJsonObject& reply);
    QJsonObject         Cooler(const QString& key) const;

    QVariantList            coolers;
    bool                    reachable   = false;
    int                     revision    = 0;
    QMap<QString, Chosen>   chosen;
    QMap<QString, QImage>   shown;
    QMap<QString, int>      shown_frame;        /* which of its frames that is */
    QColor                  accent;

    std::mutex              mutex;
    std::condition_variable cv;
    std::deque<QJsonObject> queue;
    bool                    quitting    = false;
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
