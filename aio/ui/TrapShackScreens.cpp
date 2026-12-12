/*---------------------------------------------------------*\
| TrapShackScreens.cpp                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackScreens.h"
#include "TrapShackScreenFaces.h"
#include "TrapShackSmokeTest.h"
#include "TrapShackTheme.h"
#include "aio/layout.h"

#include <QBuffer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaObject>
#include <QPainter>
#include <QUrl>

#include <utility>
#include <vector>

#ifdef _WIN32
#include "TrapShackCoolers.h"
#endif

namespace
{
    const qint64    LARGEST_GIF     = 16 * 1024 * 1024;    /* as the service accepts */
    const int       LARGEST_SOURCE  = 2048;                /* bigger pictures are scaled down as they load */

    /* The screen of a cooler in the list, the way round it is looked at */
    aio::ScreenSpec Spec(const QJsonObject& cooler)
    {
        QJsonObject     screen = cooler.value("screen").toObject();
        aio::ScreenSpec spec;
        spec.width  = (uint16_t)screen.value("width").toInt();
        spec.height = (uint16_t)screen.value("height").toInt();
        if(cooler.value("turn").toInt() % 180 != 0)
        {
            std::swap(spec.width, spec.height);
        }
        spec.shape  = screen.value("round").toBool() ? aio::ScreenShape::Circle : aio::ScreenShape::Rectangle;
        return(spec);
    }

    QSize SizeOf(const QJsonObject& cooler)
    {
        const aio::ScreenSpec spec = Spec(cooler);
        return(QSize(spec.width, spec.height));
    }

    /* Boxes are measured with the settings that change a widget's width */
    aio::Box BoxOf(const QVariant& widget, QSize size, const QJsonObject& cooler)
    {
        TrapShackScreenFaces::Values values;
        values.now        = QDateTime::currentDateTime();
        values.fahrenheit = cooler.value("fahrenheit").toBool();
        values.clock12    = cooler.value("clock12").toBool();

        const QRectF box = TrapShackScreenFaces::WidgetBox(QJsonObject::fromVariantMap(widget.toMap()), size, values);
        return(aio::Box { box.center().x(), box.center().y(), box.width(), box.height() });
    }

    int Thousandths(double at, int length)
    {
        return(qBound(0, qRound(at * 1000.0 / qMax(1, length)), 1000));
    }

    /* QML numbers arrive as doubles; a layout holds whole ones */
    QJsonObject Layout(const QVariantList& widgets)
    {
        QJsonArray list;
        for(const QVariant& entry : widgets)
        {
            QJsonObject widget = QJsonObject::fromVariantMap(entry.toMap());
            for(const char* name : { "x", "y", "size" })
            {
                widget[name] = qRound(widget.value(name).toDouble());
            }
            list.append(widget);
        }
        return(QJsonObject { { "widgets", list } });
    }

    /* Screenshot runs have no service: two sample coolers and a screen */
    QVariantList SampleCoolers()
    {
        QJsonObject screen { { "width", 320 }, { "height", 240 }, { "round", false }, { "available", true } };
        QJsonObject extreme
        {
            { "key", "0b05-1bcb-sample" }, { "name", "ASUS ROG Ryujin III Extreme" }, { "support", "experimental" },
            { "state", "ready" }, { "firmware", "AURJ3-S5F9-0104" }, { "control", true }, { "pause_armoury", true }, { "mode", "face" },
            { "face", "temps" }, { "accent", "#c8102e" }, { "fit", "cover" }, { "turn", 0 }, { "brightness", 100 },
            { "fahrenheit", false }, { "clock12", false }, { "screen", screen }, { "pump_floor", 20 }, { "fan_floor", 30 },
            { "reading", QJsonObject { { "coolant", 31.4 }, { "pump_rpm", 2290 }, { "fan_rpm", 1240 }, { "pump_percent", 55 }, { "fan_percent", 30 } } },
        };
        QJsonObject white
        {
            { "key", "0b05-1ada-sample" }, { "name", "ASUS ROG Ryujin III White Edition" }, { "support", "experimental" },
            { "state", "no_answer" }, { "firmware", "" }, { "control", false }, { "pause_armoury", false }, { "mode", "builtin" },
            { "face", "temps" }, { "accent", "#c8102e" }, { "fit", "cover" }, { "screen", screen },
            { "pump_floor", 20 }, { "fan_floor", 30 },
        };
        QJsonObject turzx
        {
            { "key", "1cbe-0088-sample" }, { "behind", false }, { "layout", QJsonObject { { "widgets", QJsonArray() } } }, { "name", "Turzx 8.8\" screen" }, { "support", "experimental" },
            { "state", "ready" }, { "firmware", "TURZX1.0" }, { "control", true }, { "pause_armoury", false }, { "mode", "face" },
            { "face", "custom" }, { "accent", "#c8102e" }, { "fit", "cover" }, { "turn", 90 }, { "brightness", 100 },
            { "fahrenheit", false }, { "clock12", false },
            { "screen", QJsonObject { { "width", 480 }, { "height", 1920 }, { "round", false }, { "available", true } } },
        };
        return(QVariantList { extreme.toVariantMap(), turzx.toVariantMap(), white.toVariantMap() });
    }
}

TrapShackScreens::TrapShackScreens(QObject* parent) : QObject(parent)
{
    worker = std::thread(&TrapShackScreens::Run, this);
}

TrapShackScreens::~TrapShackScreens()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        quitting = true;
    }
    cv.notify_all();
    worker.join();
}

QVariantList TrapShackScreens::Faces() const
{
    QVariantList list;
    for(const QString& face : TrapShackScreenFaces::Names())
    {
        list.append(QVariantMap { { "id", face }, { "title", TrapShackScreenFaces::Title(face) } });
    }
    return(list);
}

QJsonObject TrapShackScreens::Cooler(const QString& key) const
{
    for(const QVariant& entry : coolers)
    {
        QJsonObject cooler = QJsonObject::fromVariantMap(entry.toMap());
        if(cooler.value("key").toString() == key)
        {
            return(cooler);
        }
    }
    return(QJsonObject());
}

/*---------------------------------------------------------*\
| Talking to the service                                    |
\*---------------------------------------------------------*/
void TrapShackScreens::Queue(const QJsonObject& command)
{
    {
        std::lock_guard<std::mutex> lock(mutex);

        bool list = command.value("cmd").toString() == "list";
        if(list && list_queued)
        {
            return;     /* never pile up polls behind a slow reply */
        }
        list_queued = list_queued || list;
        queue.push_back(command);
    }
    cv.notify_all();
}

void TrapShackScreens::Run()
{
    while(true)
    {
        QJsonObject request;

        {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait(lock, [this]() { return(quitting || !queue.empty()); });

            if(quitting)
            {
                return;
            }

            request = queue.front();
            queue.pop_front();
            if(request.value("cmd").toString() == "list")
            {
                list_queued = false;
            }
        }

        std::string answer;
#ifdef _WIN32
        answer = TrapShackCoolers::Transact(QJsonDocument(request).toJson(QJsonDocument::Compact).toStdString(), 1500);
#endif
        QJsonObject reply = QJsonDocument::fromJson(QByteArray::fromStdString(answer)).object();

        QMetaObject::invokeMethod(this, [this, request, reply]() { Replied(request, reply); }, Qt::QueuedConnection);
    }
}

void TrapShackScreens::Replied(const QJsonObject& request, const QJsonObject& reply)
{
    QString cmd = request.value("cmd").toString();

    if(cmd == "shown")
    {
        const QByteArray rgba = QByteArray::fromBase64(reply.value("rgba").toString().toLatin1());
        const int        w    = reply.value("width").toInt();
        const int        h    = reply.value("height").toInt();

        if(w > 0 && h > 0 && rgba.size() == (qsizetype)w * h * 4)
        {
            shown[request.value("key").toString()] = QImage((const uchar*)rgba.constData(), w, h, w * 4, QImage::Format_RGBA8888).copy();
            revision++;
            emit previewChanged();
        }
        return;
    }

    /* What is behind a layout, for its preview */
    if(cmd == "behind" && !request.contains("data"))
    {
        const QImage picture = QImage::fromData(QByteArray::fromBase64(reply.value("data").toString().toLatin1()));
        if(!picture.isNull())
        {
            behind[request.value("key").toString()] = picture;
            revision++;
            emit previewChanged();
        }
        return;
    }

    if(cmd != "list")
    {
        if(!reply.isEmpty() && !reply.value("ok").toBool())
        {
            emit toast(reply.value("error").toString());
        }
        refresh();
        return;
    }

    QVariantList now = reply.value("coolers").toArray().toVariantList();
    if(reachable != !reply.isEmpty() || coolers != now)
    {
        reachable = !reply.isEmpty();
        coolers   = now;
        emit changed();
    }

    /* What a picture or GIF looks like on the screen right now */
    for(const QVariant& entry : coolers)
    {
        const QVariantMap cooler = entry.toMap();
        const QString     key    = cooler.value("key").toString();
        const QString     mode   = cooler.value("mode").toString();
        const int         frame  = cooler.value("frame").toInt();

        if(cooler.value("behind").toBool() && mode == "face" && !asked_behind.contains(key))
        {
            asked_behind.insert(key);
            Queue(QJsonObject { { "cmd", "behind" }, { "key", key } });
        }

        if(cooler.value("control").toBool() && (mode == "picture" || mode == "gif") && frame > 0 && shown_frame.value(key) != frame)
        {
            shown_frame[key] = frame;
            Queue(QJsonObject { { "cmd", "shown" }, { "key", key } });
        }
    }

    /* A live face keeps the app's accent colour */
    for(const QVariant& entry : coolers)
    {
        QVariantMap cooler = entry.toMap();
        if(accent.isValid() && cooler.value("control").toBool() && cooler.value("mode").toString() == "face"
        && QColor(cooler.value("accent").toString()) != accent)
        {
            showFace(cooler.value("key").toString(), cooler.value("face").toString(), accent);
        }
    }
}

void TrapShackScreens::refresh()
{
    if(TrapShackSmokeTest::Enabled())
    {
        if(!reachable)
        {
            reachable = true;
            coolers   = SampleCoolers();
            emit changed();
        }
        return;
    }

    Queue(QJsonObject { { "cmd", "list" } });
}

void TrapShackScreens::setControl(const QString& key, bool on)
{
    Queue(QJsonObject { { "cmd", "control" }, { "key", key }, { "on", on } });
}

void TrapShackScreens::pauseArmoury(const QString& key, bool on)
{
    Queue(QJsonObject { { "cmd", "pause_armoury" }, { "key", key }, { "on", on } });
}

void TrapShackScreens::showBuiltIn(const QString& key)
{
    Queue(QJsonObject { { "cmd", "builtin" }, { "key", key } });
}

QVariantList TrapShackScreens::WidgetKinds() const
{
    return(TrapShackScreenFaces::WidgetKinds());
}

QVariantList TrapShackScreens::templates(const QString& key) const
{
    return(TrapShackScreenFaces::Templates(SizeOf(Cooler(key))));
}

void TrapShackScreens::drawLayout(const QString& key, const QVariantList& widgets)
{
    drafts[key] = Layout(widgets);
    revision++;
    emit previewChanged();
}

void TrapShackScreens::showLayout(const QString& key, const QVariantList& widgets, const QColor& colour)
{
    drawLayout(key, widgets);
    Queue(QJsonObject { { "cmd", "face" }, { "key", key }, { "face", "custom" }, { "layout", drafts[key] }, { "accent", colour.name(QColor::HexRgb) } });
}

QVariantList TrapShackScreens::widgetBoxes(const QString& key, const QVariantList& widgets) const
{
    const QJsonObject cooler = Cooler(key);
    const QSize       size   = SizeOf(cooler);
    QVariantList      boxes;

    for(const QVariant& widget : widgets)
    {
        const aio::Box box = BoxOf(widget, size, cooler);
        boxes.append(QVariantMap { { "x", (box.x - box.w / 2) * 1000.0 / size.width() }, { "y", (box.y - box.h / 2) * 1000.0 / size.height() },
                                   { "w", box.w * 1000.0 / size.width() }, { "h", box.h * 1000.0 / size.height() } });
    }
    return(boxes);
}

QVariantMap TrapShackScreens::snap(const QString& key, const QVariantList& widgets, int index, double x, double y) const
{
    const QJsonObject     cooler = Cooler(key);
    const QSize           size   = SizeOf(cooler);
    aio::Box              moving;
    std::vector<aio::Box> others;

    for(int i = 0; i < widgets.size(); i++)
    {
        if(i == index) moving = BoxOf(widgets[i], size, cooler);
        else           others.push_back(BoxOf(widgets[i], size, cooler));
    }
    moving.x = x * size.width() / 1000.0;
    moving.y = y * size.height() / 1000.0;

    const aio::Snapped at = aio::Snap(moving, others, size.width(), size.height(), qMin(size.width(), size.height()) * 0.03);
    return(QVariantMap { { "x", Thousandths(at.x, size.width()) }, { "y", Thousandths(at.y, size.height()) },
                         { "guideX", at.guide_x ? *at.guide_x * 1000.0 / size.width() : -1.0 }, { "guideY", at.guide_y ? *at.guide_y * 1000.0 / size.height() : -1.0 } });
}

QVariantMap TrapShackScreens::place(const QString& key, const QVariantMap& widget, int column, int row) const
{
    const QJsonObject cooler = Cooler(key);
    const QSize       size   = SizeOf(cooler);
    const aio::Box    at     = aio::Placed(BoxOf(widget, size, cooler), column, row, size.width(), size.height());

    return(QVariantMap { { "x", Thousandths(at.x, size.width()) }, { "y", Thousandths(at.y, size.height()) } });
}

void TrapShackScreens::setBehind(const QString& key, const QString& file)
{
    QByteArray data;

    if(!file.isEmpty())
    {
        const QVariantMap info = choose(key, file);
        const Chosen      pick = chosen.value(key);
        forget(key);

        if(!info.value("ok").toBool())
        {
            emit toast(info.value("error").toString());
            return;
        }

        if(pick.gif)
        {
            QFile gif(pick.file);
            data = gif.open(QIODevice::ReadOnly) ? gif.readAll() : QByteArray();
        }
        else
        {
            /* Sent at the size it is shown */
            const std::optional<aio::Frame> fitted = aio::FitToScreen(TrapShackScreenFaces::ToFrame(pick.first), Spec(Cooler(key)), aio::Fit::Cover);
            QBuffer                         buffer(&data);
            if(fitted && buffer.open(QIODevice::WriteOnly))
            {
                TrapShackScreenFaces::ToImage(*fitted).save(&buffer, "PNG");
            }
        }
        if(data.isEmpty())
        {
            emit toast("Couldn't read that file.");
            return;
        }
        behind[key] = pick.first;
        asked_behind.insert(key);
    }
    else
    {
        behind.remove(key);
    }

    revision++;
    emit previewChanged();
    Queue(QJsonObject { { "cmd", "behind" }, { "key", key }, { "data", QString::fromLatin1(data.toBase64()) } });
}

void TrapShackScreens::setScreen(const QString& key, const QVariantMap& changes)
{
    QJsonObject command = QJsonObject::fromVariantMap(changes);
    command["cmd"] = QString("screen");
    command["key"] = key;
    Queue(command);
}

void TrapShackScreens::showFace(const QString& key, const QString& face, const QColor& colour)
{
    Queue(QJsonObject { { "cmd", "face" }, { "key", key }, { "face", face }, { "accent", colour.name(QColor::HexRgb) } });
}

QVariantList TrapShackScreens::ForLook() const
{
    QVariantList saved;

    for(const QVariant& entry : coolers)
    {
        const QVariantMap cooler = entry.toMap();
        const QString     mode   = cooler.value("mode").toString();

        if(cooler.value("control").toBool() && (mode == "builtin" || mode == "face"))
        {
            saved.append(QVariantMap { { "key", cooler.value("key") }, { "mode", mode }, { "face", cooler.value("face") } });
        }
    }

    return(saved);
}

void TrapShackScreens::RestoreLook(const QVariantList& saved)
{
    for(const QVariant& entry : saved)
    {
        const QVariantMap screen = entry.toMap();
        const QString     key    = screen.value("key").toString();

        /* Only a cooler that is here and switched on */
        bool here = false;
        for(const QVariant& cooler : coolers)
        {
            here = here || (cooler.toMap().value("key").toString() == key && cooler.toMap().value("control").toBool());
        }

        if(!here)
        {
            continue;
        }

        if(screen.value("mode").toString() == "builtin")
        {
            showBuiltIn(key);
        }
        else
        {
            showFace(key, screen.value("face").toString(), accent.isValid() ? accent : TrapShackTheme::DefaultAccent());
        }
    }
}

void TrapShackScreens::followAccent(const QColor& colour)
{
    accent = colour;
}

/*---------------------------------------------------------*\
| Pictures and GIFs                                         |
\*---------------------------------------------------------*/
QString TrapShackScreens::browse()
{
    return(QFileDialog::getOpenFileName(nullptr, "Choose a picture or GIF", QString(),
                                        "Pictures and GIFs (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"));
}

QVariantMap TrapShackScreens::choose(const QString& key, const QString& file)
{
    QString      path = file.startsWith("file:") ? QUrl(file).toLocalFile() : file;
    QImageReader reader(path);

    reader.setAutoTransform(true);

    QSize size = reader.size();
    if(size.width() > LARGEST_SOURCE || size.height() > LARGEST_SOURCE)
    {
        reader.setScaledSize(size.scaled(LARGEST_SOURCE, LARGEST_SOURCE, Qt::KeepAspectRatio));
    }

    Chosen pick;
    pick.file   = path;
    pick.gif    = reader.format() == "gif" && reader.imageCount() > 1;
    pick.frames = qMax(1, reader.imageCount());
    pick.bytes  = QFileInfo(path).size();
    pick.first  = reader.read();

    if(pick.first.isNull())
    {
        return(QVariantMap { { "ok", false }, { "error", "That file isn't a picture TrapShack can open." } });
    }
    if(pick.gif && pick.bytes > LARGEST_GIF)
    {
        return(QVariantMap { { "ok", false }, { "error", "GIFs can be up to 16 MB. Trim it or make it smaller first." } });
    }

    chosen[key] = pick;
    revision++;
    emit previewChanged();

    return(QVariantMap { { "ok", true }, { "gif", pick.gif }, { "frames", pick.frames }, { "url", QUrl::fromLocalFile(path) }, { "bytes", pick.bytes }, { "limit", LARGEST_GIF },
                         { "name", QFileInfo(path).fileName() } });
}

void TrapShackScreens::setFit(const QString& key, const QString& fit)
{
    if(chosen.contains(key) && (fit == "cover" || fit == "contain"))
    {
        chosen[key].fit = fit;
        revision++;
        emit previewChanged();
    }
}

void TrapShackScreens::forget(const QString& key)
{
    chosen.remove(key);
    revision++;
    emit previewChanged();
}

void TrapShackScreens::send(const QString& key)
{
    if(!chosen.contains(key))
    {
        return;
    }

    const Chosen& pick = chosen[key];

    if(pick.gif)
    {
        QFile file(pick.file);
        if(!file.open(QIODevice::ReadOnly) || file.size() > LARGEST_GIF)
        {
            emit toast("Couldn't read that GIF.");
            return;
        }
        Queue(QJsonObject { { "cmd", "gif" }, { "key", key }, { "fit", pick.fit }, { "data", QString::fromLatin1(file.readAll().toBase64()) } });
    }
    else
    {
        aio::ScreenSpec           spec   = Spec(Cooler(key));
        std::optional<aio::Frame> fitted = aio::FitToScreen(TrapShackScreenFaces::ToFrame(pick.first), spec, pick.fit == "contain" ? aio::Fit::Contain : aio::Fit::Cover);
        if(!fitted)
        {
            return;
        }

        QByteArray rgba((const char*)fitted->rgba.data(), (int)fitted->rgba.size());
        Queue(QJsonObject { { "cmd", "picture" }, { "key", key }, { "width", spec.width }, { "height", spec.height },
                            { "rgba", QString::fromLatin1(rgba.toBase64()) } });
    }

    chosen.remove(key);
    revision++;
    emit previewChanged();
}

/*---------------------------------------------------------*\
| Previews, exactly as the panel shows them                 |
\*---------------------------------------------------------*/
QImage TrapShackScreens::Preview(const QString& id)
{
    QStringList parts = id.split('/');

    if(parts.size() >= 2 && parts[0] == "chosen")
    {
        QJsonObject cooler = Cooler(parts[1]);
        if(!chosen.contains(parts[1]) || cooler.isEmpty())
        {
            return(QImage());
        }

        const Chosen&             pick   = chosen[parts[1]];
        std::optional<aio::Frame> fitted = aio::FitToScreen(TrapShackScreenFaces::ToFrame(pick.first), Spec(cooler),
                                                            pick.fit == "contain" ? aio::Fit::Contain : aio::Fit::Cover);
        return(fitted ? TrapShackScreenFaces::Shown(*fitted) : QImage());
    }

    if(parts.size() >= 2 && parts[0] == "shown")
    {
        return(shown.value(parts[1]));
    }

    /* face/<face>/<key>/<accent>/<cpu>/<gpu>/<cpu load>/<gpu load>/... */
    if(parts.size() >= 8 && parts[0] == "face")
    {
        QJsonObject cooler = Cooler(parts[2]);
        QJsonObject reading = cooler.value("reading").toObject();
        if(cooler.isEmpty())
        {
            return(QImage());
        }

        /* A screen of its own shows the cooler next to it, as the service does */
        for(const QVariant& other : coolers)
        {
            reading = reading.isEmpty() ? QJsonObject::fromVariantMap(other.toMap()).value("reading").toObject() : reading;
        }

        aio::ScreenSpec              spec = Spec(cooler);
        TrapShackScreenFaces::Values values;
        values.cpu      = parts[4].toDouble();
        values.gpu      = parts[5].toDouble();
        values.cpu_load = parts[6].toDouble();
        values.gpu_load = parts[7].toDouble();
        values.coolant  = reading.value("coolant").isDouble() ? reading.value("coolant").toDouble() : -1.0;
        values.pump_rpm = reading.value("pump_rpm").isDouble() ? reading.value("pump_rpm").toInt() : -1;
        values.fan_rpm  = reading.value("fan_rpm").isDouble() ? reading.value("fan_rpm").toInt() : -1;
        values.now      = QDateTime::currentDateTime();
        values.fahrenheit = cooler.value("fahrenheit").toBool();
        values.clock12    = cooler.value("clock12").toBool();

        if(parts[1] == "custom")
        {
            const QSize       size(spec.width, spec.height);
            const QJsonObject layout = drafts.value(parts[2], cooler.value("layout").toObject());
            const QImage      under  = behind.value(parts[2]);
            QImage            image  = TrapShackScreenFaces::RenderLayout(layout, size, spec.shape == aio::ScreenShape::Circle, QColor("#" + parts[3]), values, !under.isNull());

            std::optional<aio::Frame> fitted = under.isNull() ? std::nullopt : aio::FitToScreen(TrapShackScreenFaces::ToFrame(under), spec, aio::Fit::Cover);
            if(fitted)
            {
                QImage whole = TrapShackScreenFaces::ToImage(*fitted);
                QPainter(&whole).drawImage(0, 0, image);
                image = whole;
            }
            return(TrapShackScreenFaces::Shown(TrapShackScreenFaces::ToFrame(image)));
        }

        QImage face = TrapShackScreenFaces::Render(parts[1], QSize(spec.width, spec.height), spec.shape == aio::ScreenShape::Circle,
                                                   QColor("#" + parts[3]), values);
        return(TrapShackScreenFaces::Shown(TrapShackScreenFaces::ToFrame(face)));
    }

    return(QImage());
}

TrapShackScreenImages::TrapShackScreenImages(TrapShackScreens* owner) : QQuickImageProvider(QQuickImageProvider::Image), screens(owner)
{
}

QImage TrapShackScreenImages::requestImage(const QString& id, QSize* size, const QSize& requested)
{
    QImage image = screens->Preview(id);

    if(size != nullptr)
    {
        *size = image.size();
    }
    if(requested.isValid() && !image.isNull())
    {
        image = image.scaled(requested, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return(image);
}
