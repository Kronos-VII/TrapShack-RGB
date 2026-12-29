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
#include "aio/clip.h"
#include "aio/layout.h"

#include <QBuffer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaObject>
#include <QPainter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#include "TrapShackCoolers.h"
#endif

namespace
{
    const size_t    LARGEST_CLIP    = 15 * 1024 * 1024;    /* the service accepts 16 MB */
    const int       QUALITIES[]     = { 92, 82, 70, 55, 40 };   /* JPEG: the best that fits */
    const int       MOST_RECENT     = 24;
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
    QJsonObject Layout(const QVariantMap& layout)
    {
        QJsonArray list;
        for(const QVariant& entry : layout.value("widgets").toList())
        {
            QJsonObject widget = QJsonObject::fromVariantMap(entry.toMap());
            for(const char* name : { "x", "y", "size" })
            {
                widget[name] = qRound(widget.value(name).toDouble());
            }
            list.append(widget);
        }
        QJsonObject whole { { "widgets", list } };
        if(!layout.value("back").toString().isEmpty())
        {
            whole["back"] = layout.value("back").toString();
        }
        return(whole);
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
            { "fahrenheit", false }, { "clock12", false }, { "back", "wave" }, { "off_with_pc", true }, { "screen", screen }, { "pump_floor", 20 }, { "fan_floor", 30 },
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
            { "key", "1cbe-0088-sample" }, { "behind", true }, { "layout", QJsonObject::fromVariantMap(TrapShackScreenFaces::Templates(QSize(1920, 480), true)[0].toMap()) }, { "name", "Turzx 8.8\" screen" }, { "support", "experimental" },
            { "state", "ready" }, { "firmware", "TURZX1.0" }, { "control", true }, { "pause_armoury", false }, { "mode", "face" },
            { "face", "custom" }, { "accent", "#c8102e" }, { "fit", "cover" }, { "turn", 90 }, { "brightness", 100 },
            { "fahrenheit", false }, { "clock12", false }, { "back", "wave" }, { "off_with_pc", true },
            { "screen", QJsonObject { { "width", 480 }, { "height", 1920 }, { "round", false }, { "available", true } } },
        };
        return(QVariantList { extreme.toVariantMap(), turzx.toVariantMap(), white.toVariantMap() });
    }
}

TrapShackScreens::TrapShackScreens(QObject* parent) : QObject(parent)
{
    /* Layouts worked on before, shown or not */
    QSettings* settings = TrapShackTheme::Settings();
    saved  = QJsonDocument::fromJson(settings->value("screens/templates").toByteArray()).array();
    recent = QJsonDocument::fromJson(settings->value("screens/recent").toByteArray()).array();
    cooled = settings->value("screens/cooled", false).toBool();
    settings->beginGroup("screens/layouts");
    for(const QString& key : settings->childKeys())
    {
        drafts[key] = QJsonDocument::fromJson(settings->value(key).toByteArray()).object();
    }
    settings->endGroup();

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
    stop_making = true;
    if(maker.joinable())
    {
        maker.join();
    }
}

/* The interface reads the list again before anything connected to the
   signal runs, so the old one goes first */
void TrapShackScreens::Tell()
{
    coolers_script = QJSValue();
    emit changed();
}

void TrapShackScreens::SetEngine(QJSEngine* now)
{
    coolers_script = QJSValue();
    engine         = now;
}

QJSValue TrapShackScreens::CoolersScript() const
{
    if(coolers_script.isUndefined() && engine != nullptr)
    {
        coolers_script = engine->toScriptValue(coolers);
    }
    return(coolers_script);
}

bool TrapShackScreens::Has(bool cools) const
{
    for(const QVariant& entry : coolers)
    {
        if(entry.toMap().contains("pump_floor") == cools)
        {
            return(true);
        }
    }
    return(false);
}

/* With the service away nobody knows: then as it was last time */
bool TrapShackScreens::Any() const
{
    return(reachable ? !coolers.isEmpty() : TrapShackTheme::Settings()->value("screens/any", false).toBool());
}

QVariantList TrapShackScreens::Backgrounds() const
{
    const auto one = [](const char* text, const char* value) { return(QVariant(QVariantMap { { "text", text }, { "value", value } })); };
    return(QVariantList { one("Waves", "wave"), one("Silk", "silk"), one("Angular", "angular"), one("Diagonal", "diagonal"),
                         one("Graphite", "graphite"), one("Three parts", "pillars"), one("Three parts, wide", "triptych"), one("Glow", "glow"), one("Your color", "colour"), one("Black", "black") });
}

QVariantList TrapShackScreens::Faces() const
{
    QVariantList list;
    for(const QString& face : TrapShackScreenFaces::Names())
    {
        list.append(QVariantMap { { "id", face }, { "title", TrapShackScreenFaces::Title(face) },
                                   { "group", face == "logo" || face == "clock" ? "minimal" : face == "cooler" ? "performance" : "system" } });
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
        /* An animation is megabytes to hand over, save or copy */
        const QString cmd  = request.value("cmd").toString();
        const bool    slow = request.contains("data") || cmd == "keep" || cmd == "recall";
        answer = TrapShackCoolers::Transact(QJsonDocument(request).toJson(QJsonDocument::Compact).toStdString(), slow ? 20000 : 1500);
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
        if(!reply.value("ok").toBool())
        {
            emit failed(reply.isEmpty() ? QString("The background service didn't answer. Try again in a moment.") : reply.value("error").toString());
        }
        refresh();
        return;
    }

    QVariantList  now  = reply.value("coolers").toArray().toVariantList();
    const QString asus = reply.value("asus_check").toString();

    if(asus_seconds != reply.value("asus_seconds").toInt())
    {
        asus_seconds = reply.value("asus_seconds").toInt();
        emit asusMoved();
    }
    if(reachable != !reply.isEmpty() || coolers != now || asus_check != asus)
    {
        reachable     = !reply.isEmpty();
        coolers       = now;
        asus_check    = asus;
        if(reachable)
        {
            cooled = Has(true);
            TrapShackTheme::Settings()->setValue("screens/any", !coolers.isEmpty());
            TrapShackTheme::Settings()->setValue("screens/cooled", cooled);
        }
        Tell();
    }

    /* What a picture or GIF looks like on the screen right now */
    for(const QVariant& entry : coolers)
    {
        const QVariantMap cooler = entry.toMap();
        const QString     key    = cooler.value("key").toString();
        const QString     mode   = cooler.value("mode").toString();
        const int         frame  = cooler.value("frame").toInt();

        if(cooler.value("behind").toBool() && !asked_behind.contains(key))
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
            /* Not a new choice: a GIF on its way to it still goes on */
            Queue(QJsonObject { { "cmd", "accent" }, { "key", cooler.value("key").toString() }, { "accent", accent.name(QColor::HexRgb) } });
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
            Tell();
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

void TrapShackScreens::AskAsus()
{
    Queue(QJsonObject { { "cmd", "asus_check" } });
}

void TrapShackScreens::showBuiltIn(const QString& key)
{
    Supersede(key, false);
    Queue(QJsonObject { { "cmd", "builtin" }, { "key", key } });
}

QVariantList TrapShackScreens::WidgetKinds() const
{
    return(TrapShackScreenFaces::WidgetKinds());
}

QVariantList TrapShackScreens::templates(const QString& key) const
{
    return(TrapShackScreenFaces::Templates(SizeOf(Cooler(key)), Cooling()));
}

QVariantMap TrapShackScreens::faceLayout(const QString& key, const QString& face) const
{
    return(TrapShackScreenFaces::AsLayout(face, SizeOf(Cooler(key)), Cooling()));
}

QVariantMap TrapShackScreens::layout(const QString& key) const
{
    return(drafts.value(key, Cooler(key).value("layout").toObject()).toVariantMap());
}

void TrapShackScreens::Keep(const char* name, const QJsonArray& list)
{
    if(!TrapShackSmokeTest::Enabled())
    {
        TrapShackTheme::Settings()->setValue(QString("screens/") + name, QJsonDocument(list).toJson(QJsonDocument::Compact));
    }
    emit keptChanged();
}

bool TrapShackScreens::saveTemplate(const QString& title, const QVariantMap& layout)
{
    QJsonObject entry = Layout(layout);
    if(title.trimmed().isEmpty() || !aio::CleanLayout(QJsonDocument(entry).toJson(QJsonDocument::Compact).toStdString()))
    {
        return(false);
    }
    entry["title"] = title.trimmed();
    entry["shape"] = layout.value("shape").toDouble();

    int at = 0;
    while(at < saved.size() && saved[at].toObject().value("title") != entry["title"]) at++;
    if(at < saved.size()) saved[at] = entry;
    else                  saved.append(entry);

    Keep("templates", saved);
    return(true);
}

void TrapShackScreens::removeTemplate(int index)
{
    if(index >= 0 && index < saved.size())
    {
        saved.removeAt(index);
        Keep("templates", saved);
    }
}

/*---------------------------------------------------------*\
| A template as a file, to give to someone else             |
\*---------------------------------------------------------*/
static const char* const DESIGN_FILES = "Screen designs (*.trapscreen)";
static const char* const DESIGN_MARK  = "trapshack_screen";

bool TrapShackScreens::writeTemplate(int index, const QString& file) const
{
    if(index < 0 || index >= saved.size())
    {
        return(false);
    }
    QJsonObject entry = saved[index].toObject();
    entry[DESIGN_MARK] = 1;

    QSaveFile out(file);
    return(out.open(QIODevice::WriteOnly) && out.write(QJsonDocument(entry).toJson()) > 0 && out.commit());
}

QVariantMap TrapShackScreens::takeTemplate(const QString& file)
{
    QFile in(file);
    if(!in.open(QIODevice::ReadOnly) || in.size() > 64 * 1024)
    {
        return(QVariantMap());
    }

    /* It may come from anyone: only what a layout can hold is taken from it */
    const QJsonObject                given = QJsonDocument::fromJson(in.readAll()).object();
    const std::optional<std::string> clean = given.contains(DESIGN_MARK) ? aio::CleanLayout(QJsonDocument(given).toJson(QJsonDocument::Compact).toStdString()) : std::nullopt;
    const QString                    named = given.value("title").toString().simplified().left(40);
    const double                     shape = given.value("shape").toDouble();
    if(!clean || named.isEmpty() || !(shape >= 0.05 && shape <= 20))
    {
        return(QVariantMap());
    }

    const auto taken = [this](const QString& title)
    {
        return(std::any_of(saved.begin(), saved.end(), [&title](const QJsonValue& other) { return(other.toObject().value("title").toString() == title); }));
    };
    QString title = named;
    for(int i = 2; taken(title); i++) title = QString("%1 %2").arg(named).arg(i);

    QJsonObject entry = QJsonDocument::fromJson(QByteArray::fromStdString(*clean)).object();
    entry["title"]    = title;
    entry["shape"]    = shape;
    saved.append(entry);
    Keep("templates", saved);
    return(QVariantMap { { "title", title }, { "shape", shape } });
}

void TrapShackScreens::shareTemplate(int index)
{
    if(index < 0 || index >= saved.size())
    {
        return;
    }
    static const QRegularExpression NOT_IN_NAMES("[<>:\"/\\\\|?*\\x00-\\x1f]");
    const QString title = saved[index].toObject().value("title").toString().remove(NOT_IN_NAMES);
    const QString file  = QFileDialog::getSaveFileName(nullptr, "Save this design as a file", title + ".trapscreen", DESIGN_FILES);
    if(!file.isEmpty() && !writeTemplate(index, file))
    {
        emit failed("The design couldn't be saved there.");
    }
}

QVariantMap TrapShackScreens::openTemplate()
{
    const QString file = QFileDialog::getOpenFileName(nullptr, "Open a screen design", QString(), DESIGN_FILES);
    if(file.isEmpty())
    {
        return(QVariantMap());
    }
    const QVariantMap added = takeTemplate(file);
    if(added.isEmpty())
    {
        emit failed("That file isn't a screen design from TrapShack.");
    }
    return(added);
}

void TrapShackScreens::drawLayout(const QString& key, const QVariantMap& layout)
{
    drafts[key] = Layout(layout);
    if(layout.value("bare").toBool()) bare.insert(key);
    else                              bare.remove(key);
    revision++;
    emit previewChanged();
}

/* A layout as the service keeps it, so two that say the same are the same */
static std::optional<std::string> Clean(const QByteArray& layout)
{
    return(aio::CleanLayout(layout.toStdString()));
}

bool TrapShackScreens::unsent(const QString& key) const
{
    const auto json = [](const QJsonObject& layout) { return(QJsonDocument(layout).toJson(QJsonDocument::Compact)); };
    return(drafts.contains(key) && Clean(json(drafts[key])) != Clean(json(Cooler(key).value("layout").toObject())));
}

void TrapShackScreens::keepLayout(const QString& key) const
{
    if(drafts.contains(key) && !TrapShackSmokeTest::Enabled())
    {
        TrapShackTheme::Settings()->setValue("screens/layouts/" + key, QJsonDocument(drafts[key]).toJson(QJsonDocument::Compact));
    }
}

void TrapShackScreens::showLayout(const QString& key, const QColor& colour)
{
    Supersede(key, false);
    keepLayout(key);
    Queue(QJsonObject { { "cmd", "face" }, { "key", key }, { "face", "custom" }, { "layout", QJsonObject::fromVariantMap(layout(key)) }, { "accent", colour.name(QColor::HexRgb) } });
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

void TrapShackScreens::removeBehind(const QString& key)
{
    Supersede(key, true);
    behind.remove(key);
    bare.remove(key);
    revision++;
    emit previewChanged();
    Queue(QJsonObject { { "cmd", "behind" }, { "key", key }, { "data", QString() } });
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
    Supersede(key, false);
    Queue(QJsonObject { { "cmd", "face" }, { "key", key }, { "face", face }, { "accent", colour.name(QColor::HexRgb) } });
}

/* The copy a look has for a screen */
static QString KeptFor(const QVariantList& look, const QString& key)
{
    for(const QVariant& entry : look)
    {
        if(entry.toMap().value("key").toString() == key)
        {
            return(entry.toMap().value("kept").toString());
        }
    }
    return(QString());
}

/* Its face is a layout of your own */
static bool OwnLayout(const QVariantMap& cooler)
{
    return(cooler.value("mode").toString() == "face" && cooler.value("face").toString() == "custom");
}

static bool HasPicture(const QVariantMap& cooler)
{
    const QString mode = cooler.value("mode").toString();
    return(mode == "picture" || mode == "gif" || (OwnLayout(cooler) && cooler.value("behind").toBool()));
}

/* What a look holds of a screen, its picture aside */
static QVariantMap Shown(const QVariantMap& cooler)
{
    QVariantMap screen { { "key", cooler.value("key") }, { "mode", cooler.value("mode") }, { "face", cooler.value("face") },
                         { "brightness", cooler.value("brightness") }, { "back", cooler.value("back") } };
    if(OwnLayout(cooler))
    {
        screen["layout"] = QJsonDocument(QJsonObject::fromVariantMap(cooler.value("layout").toMap())).toJson(QJsonDocument::Compact);
    }
    return(screen);
}

QVariantList TrapShackScreens::ForLook(const QVariantList& replaced)
{
    QVariantList saved;

    for(const QVariant& entry : coolers)
    {
        const QVariantMap cooler = entry.toMap();

        if(cooler.value("control").toBool() && !cooler.value("mode").toString().isEmpty())
        {
            QVariantMap screen = Shown(cooler);
            if(HasPicture(cooler))
            {
                const QString key    = screen.value("key").toString();
                const QString before = KeptFor(replaced, key);
                const QString name   = before.isEmpty() ? QUuid::createUuid().toString(QUuid::Id128) : before;
                screen["kept"] = name;
                Queue(QJsonObject { { "cmd", "keep" }, { "key", key }, { "name", name } });
            }
            saved.append(screen);
        }
    }

    return(saved);
}

bool TrapShackScreens::Differ(const QVariantList& saved, const QVariantList& coolers)
{
    for(const QVariant& entry : coolers)
    {
        const QVariantMap cooler = entry.toMap();
        const auto        kept   = std::find_if(saved.begin(), saved.end(), [&cooler](const QVariant& one) { return(one.toMap().value("key") == cooler.value("key")); });

        if(kept == saved.end() || !cooler.value("control").toBool() || cooler.value("mode").toString().isEmpty())
        {
            continue;
        }

        const QVariantMap before = kept->toMap();
        const QVariantMap now    = Shown(cooler);
        const bool        face   = now.value("mode").toString() == "face";
        const auto        other  = [&before, &now](const char* setting) { return(before.value(setting).toString() != now.value(setting).toString()); };

        if(other("mode") || other("brightness") || (face && (other("face") || other("back"))) || HasPicture(cooler) == before.value("kept").toString().isEmpty()
           || (now.contains("layout") && Clean(before.value("layout").toByteArray()) != Clean(now.value("layout").toByteArray())))
        {
            return(true);
        }
    }

    return(false);
}

void TrapShackScreens::RestoreLook(const QVariantList& saved)
{
    for(const QVariant& entry : saved)
    {
        const QVariantMap screen = entry.toMap();
        const QString     key    = screen.value("key").toString();

        /* Only a cooler that is here and switched on */
        const QJsonObject cooler = Cooler(key);
        if(!cooler.value("control").toBool())
        {
            continue;
        }

        QVariantMap settings;
        for(const char* setting : { "brightness", "back" })
        {
            if(screen.value(setting).isValid()) settings[setting] = screen.value(setting);
        }
        if(!settings.isEmpty())
        {
            setScreen(key, settings);
        }

        const QColor        colour = accent.isValid() ? accent : TrapShackTheme::DefaultAccent();
        const QJsonDocument layout = QJsonDocument::fromJson(screen.value("layout").toByteArray());
        const QString       kept   = screen.value("kept").toString();

        if(!kept.isEmpty())
        {
            Supersede(key, layout.isObject());
            Queue(QJsonObject { { "cmd", "recall" }, { "key", key }, { "name", kept } });
        }

        if(screen.value("mode").toString() == "builtin")
        {
            showBuiltIn(key);
        }
        else if(layout.isObject())
        {
            if(!kept.isEmpty())
            {
                Queue(QJsonObject { { "cmd", "behind" }, { "key", key } });      /* for the preview */
            }
            else if(cooler.value("behind").toBool())
            {
                removeBehind(key);
            }
            drawLayout(key, layout.object().toVariantMap());
            showLayout(key, colour);
        }
        else if(screen.value("mode").toString() == "face")
        {
            showFace(key, screen.value("face").toString(), colour);
        }
    }
}

void TrapShackScreens::ForgetLook(const QVariantList& saved, const QVariantList& but_for)
{
    for(const QVariant& entry : saved)
    {
        const QString kept = entry.toMap().value("kept").toString();
        if(!kept.isEmpty() && KeptFor(but_for, entry.toMap().value("key").toString()) != kept)
        {
            Queue(QJsonObject { { "cmd", "drop" }, { "name", kept } });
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
QString TrapShackScreens::browse(const QString& kind)
{
    const QString both = "Pictures and GIFs (*.png *.jpg *.jpeg *.bmp *.gif *.webp)";
    const bool    gif  = kind == "gif";

    if(kind.isEmpty())
    {
        return(QFileDialog::getOpenFileName(nullptr, "Choose a picture or GIF", QString(), both));
    }
    return(QFileDialog::getOpenFileName(nullptr, gif ? "Choose a GIF" : "Choose a picture", QString(),
                                        QString(gif ? "GIFs (*.gif *.webp)" : "Pictures (*.png *.jpg *.jpeg *.bmp *.webp)") + ";;" + both));
}

/* What was moved or deleted since is left out */
QVariantList TrapShackScreens::Recent() const
{
    QVariantList list;
    for(const QJsonValue& entry : recent)
    {
        const QString path = entry.toObject().value("path").toString();
        if(QFileInfo::exists(path))
        {
            list.append(QVariantMap { { "path", path }, { "url", QUrl::fromLocalFile(path) }, { "name", QFileInfo(path).fileName() }, { "gif", entry.toObject().value("gif").toBool() } });
        }
    }
    return(list);
}

void TrapShackScreens::forgetRecent(const QString& path)
{
    for(int i = recent.size() - 1; i >= 0; i--)
    {
        if(recent[i].toObject().value("path").toString() == path) recent.removeAt(i);
    }
    Keep("recent", recent);
}

QVariantMap TrapShackScreens::choose(const QString& key, const QString& file, bool behind_layout)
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
    pick.behind = behind_layout;
    pick.gif    = reader.supportsAnimation() && reader.imageCount() != 1;
    pick.first  = reader.read();

    if(pick.first.isNull())
    {
        return(QVariantMap { { "ok", false }, { "error", "That file isn't a picture TrapShack can open." } });
    }

    chosen[key] = pick;
    revision++;
    emit previewChanged();

    const QSize screen = SizeOf(Cooler(key));
    return(QVariantMap { { "ok", true }, { "gif", pick.gif }, { "behind", behind_layout }, { "url", QUrl::fromLocalFile(path) }, { "name", QFileInfo(path).fileName() }, { "path", path },
                         { "detail", QString::fromUtf8("%1 × %2, made to fit the screen's %3 × %4").arg(size.width()).arg(size.height()).arg(screen.width()).arg(screen.height()) } });
}

void TrapShackScreens::setBehind(const QString& key, bool behind_layout)
{
    if(chosen.contains(key))
    {
        chosen[key].behind = behind_layout;
    }
}

void TrapShackScreens::setFit(const QString& key, const QString& fit)
{
    if(chosen.contains(key))
    {
        chosen[key].placing     = Placing();
        chosen[key].placing.fit = fit;
        revision++;
        emit previewChanged();
    }
}

void TrapShackScreens::setZoom(const QString& key, double zoom)
{
    if(chosen.contains(key))
    {
        chosen[key].placing.zoom = qBound(1.0, zoom, 4.0);
        revision++;
        emit previewChanged();
    }
}

void TrapShackScreens::move(const QString& key, double dx, double dy)
{
    if(!chosen.contains(key))
    {
        return;
    }

    Placing&     placing = chosen[key].placing;
    const QRectF at      = placed(key);
    const double free_x  = 1.0 - at.width();
    const double free_y  = 1.0 - at.height();

    if(qAbs(free_x) > 0.001) placing.x = qBound(0.0, placing.x + dx / free_x, 1.0);
    if(qAbs(free_y) > 0.001) placing.y = qBound(0.0, placing.y + dy / free_y, 1.0);

    revision++;
    emit previewChanged();
}

QRectF TrapShackScreens::PlacedRect(QSize picture, QSize screen, const Placing& placing)
{
    const double across = (double)screen.width() / picture.width();
    const double down   = (double)screen.height() / picture.height();
    const double scale  = (placing.fit == "cover" ? qMax(across, down) : qMin(across, down)) * placing.zoom;
    const QSizeF size(picture.width() * scale, picture.height() * scale);

    return(QRectF(QPointF((screen.width() - size.width()) * placing.x, (screen.height() - size.height()) * placing.y), size));
}

QRectF TrapShackScreens::placed(const QString& key) const
{
    const QSize screen = SizeOf(Cooler(key));
    if(!chosen.contains(key) || screen.isEmpty())
    {
        return(QRectF());
    }

    const QRectF at = PlacedRect(chosen[key].first.size(), screen, chosen[key].placing);
    return(QRectF(at.x() / screen.width(), at.y() / screen.height(), at.width() / screen.width(), at.height() / screen.height()));
}

QImage TrapShackScreens::Placed(const QImage& picture, QSize screen, const Placing& placing)
{
    QImage whole(screen, QImage::Format_RGB32);
    whole.fill(Qt::black);

    QPainter p(&whole);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    if(placing.fit == "blur")
    {
        /* Very small and back up again is a blur */
        const QImage small = picture.scaled(screen / 24 + QSize(1, 1), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.drawImage(PlacedRect(small.size(), screen, Placing()), small);
        p.fillRect(whole.rect(), QColor(0, 0, 0, 110));
    }

    /* Only the part that shows is scaled */
    const QRectF at     = PlacedRect(picture.size(), screen, placing);
    const double scale  = at.width() / picture.width();
    const QRectF seen   = at & QRectF(whole.rect());
    const QRect  source = QRectF((seen.x() - at.x()) / scale, (seen.y() - at.y()) / scale, seen.width() / scale, seen.height() / scale).toAlignedRect() & picture.rect();
    const QRectF target(at.x() + source.x() * scale, at.y() + source.y() * scale, source.width() * scale, source.height() * scale);

    p.drawImage(target, picture.copy(source).scaled(target.size().toSize().expandedTo(QSize(1, 1)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    return(whole);
}

/*---------------------------------------------------------*\
| A GIF of any size and speed as a clip of the screen's own |
| size, with no more frames than it can show, at the best   |
| quality the service takes. Not on the app's own thread    |
\*---------------------------------------------------------*/
QByteArray TrapShackScreens::MakeClip(const QString& file, QSize screen, const Placing& placing, int frame_ms, QString& problem)
{
    std::vector<std::chrono::milliseconds> delays;
    {
        QImageReader reader(file);
        while(!stop_making && reader.canRead() && !reader.read().isNull())
        {
            delays.emplace_back(reader.nextImageDelay());
        }
    }

    const std::vector<aio::KeptFrame> kept = aio::KeepFrames(delays, std::chrono::milliseconds(qMax(frame_ms, 25)));
    if(kept.empty())
    {
        problem = "That GIF can't be read. It may be damaged.";
        return(QByteArray());
    }

    for(const int quality : QUALITIES)
    {
        std::vector<uint8_t> clip = aio::NewClip();
        QImageReader         reader(file);
        size_t               next = 0;

        for(size_t i = 0; i < delays.size() && next < kept.size() && clip.size() <= LARGEST_CLIP && !stop_making; i++)
        {
            const QImage image = reader.read();
            if(image.isNull())
            {
                break;
            }
            if(kept[next].index != i)
            {
                continue;
            }

            QByteArray jpeg;
            QBuffer    buffer(&jpeg);
            buffer.open(QIODevice::WriteOnly);
            Placed(image, screen, placing).save(&buffer, "JPG", quality);
            aio::AddToClip(clip, (const uint8_t*)jpeg.constData(), (size_t)jpeg.size(), kept[next].delay);
            next++;

            const int percent = (int)(next * 100 / kept.size());
            QMetaObject::invokeMethod(this, [this, percent]() { if(preparing >= 0 && preparing != percent) { preparing = percent; emit preparingChanged(); } }, Qt::QueuedConnection);
        }

        if(stop_making || (next == kept.size() && clip.size() <= LARGEST_CLIP))
        {
            return(QByteArray((const char*)clip.data(), (qsizetype)clip.size()));
        }
    }

    problem = "That GIF is too long for a screen. Use a shorter part of it.";
    return(QByteArray());
}

void TrapShackScreens::Supersede(const QString& key, bool behind_layout)
{
    if(preparing_for == key && preparing_behind == behind_layout)
    {
        preparing_for.clear();
        stop_making = true;
    }
}

void TrapShackScreens::SendAnimation(const QString& key, const Chosen& pick)
{
    if(maker.joinable())
    {
        maker.join();
    }

    const QJsonObject cooler = Cooler(key);
    const QSize       screen = SizeOf(cooler);
    const int         apart  = cooler.value("screen").toObject().value("frame_ms").toInt();

    stop_making      = false;
    preparing_for    = key;
    preparing_behind = pick.behind;
    preparing        = 0;
    emit preparingChanged();

    maker = std::thread([this, key, pick, screen, apart]()
    {
        QString          problem;
        const QByteArray clip = MakeClip(pick.file, screen, pick.placing, apart, problem);

        QMetaObject::invokeMethod(this, [this, key, pick, clip, problem]()
        {
            const bool wanted = !preparing_for.isEmpty();

            preparing_for.clear();
            preparing = -1;
            emit preparingChanged();

            if(!wanted)
            {
                return;
            }
            if(!problem.isEmpty())
            {
                emit failed(problem);
                return;
            }
            Queue(QJsonObject { { "cmd", pick.behind ? "behind" : "gif" }, { "key", key }, { "data", QString::fromLatin1(clip.toBase64()) } });
        }, Qt::QueuedConnection);
    });
}

void TrapShackScreens::forget(const QString& key)
{
    chosen.remove(key);
    revision++;
    emit previewChanged();
}

void TrapShackScreens::send(const QString& key)
{
    const QSize screen = SizeOf(Cooler(key));
    if(!chosen.contains(key) || screen.isEmpty() || (chosen[key].gif && preparing >= 0))
    {
        return;
    }

    Supersede(key, chosen[key].behind);

    const Chosen pick  = chosen.take(key);
    const QImage first = Placed(pick.first, screen, pick.placing);

    forgetRecent(pick.file);
    recent.prepend(QJsonObject { { "path", pick.file }, { "gif", pick.gif } });
    while(recent.size() > MOST_RECENT) recent.removeLast();
    Keep("recent", recent);

    if(pick.behind)
    {
        behind[key] = first;
        bare.remove(key);
        asked_behind.insert(key);
    }

    if(pick.gif)
    {
        SendAnimation(key, pick);
    }
    else if(pick.behind)
    {
        QByteArray png;
        QBuffer    buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        first.save(&buffer, "PNG");
        Queue(QJsonObject { { "cmd", "behind" }, { "key", key }, { "data", QString::fromLatin1(png.toBase64()) } });
    }
    else
    {
        const aio::Frame frame = TrapShackScreenFaces::ToFrame(first);
        const QByteArray rgba((const char*)frame.rgba.data(), (qsizetype)frame.rgba.size());
        Queue(QJsonObject { { "cmd", "picture" }, { "key", key }, { "width", frame.width }, { "height", frame.height }, { "rgba", QString::fromLatin1(rgba.toBase64()) } });
    }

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

        const Chosen& pick = chosen[parts[1]];
        return(TrapShackScreenFaces::Shown(TrapShackScreenFaces::ToFrame(Placed(pick.first, SizeOf(cooler), pick.placing))));
    }

    if(parts.size() >= 2 && parts[0] == "shown")
    {
        return(shown.value(parts[1]));
    }

    if(parts.size() >= 4 && parts[0] == "back")
    {
        const QSize size = SizeOf(Cooler(parts[2]));
        return(size.isEmpty() ? QImage() : TrapShackScreenFaces::Background(size, QColor("#" + parts[3]), parts[1]));
    }

    /* face/<face>/<key>/<accent>/<cpu>/<gpu>/<cpu load>/<gpu load>/<behind it>/<tick>/...;
       with a tick "still<n>" everything read stays as it was the first time. The
       faces "template-<n>" and "saved-<n>" are layouts to start from, as they would look */
    const bool over = parts[0] == "over";       /* with nothing behind it */
    if(parts.size() >= 9 && (parts[0] == "face" || over))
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
        const bool still = parts.value(9).startsWith("still");
        if(!still)
        {
            pasts[parts[2]].Add(values);
        }
        else if(stills.value(parts[2]).since != parts[9])
        {
            stills[parts[2]] = Still { parts[9], values, pasts.value(parts[2]) };
        }
        else
        {
            values = stills[parts[2]].values;
        }
        values.past       = still ? &stills[parts[2]].past : &pasts[parts[2]];
        values.fahrenheit = cooler.value("fahrenheit").toBool();
        values.clock12    = cooler.value("clock12").toBool();
        values.back       = parts[8].isEmpty() ? cooler.value("back").toString() : parts[8];

        if(over)
        {
            const QJsonObject layout = parts[1] == "custom" ? drafts.value(parts[2], cooler.value("layout").toObject()) : Layout(faceLayout(parts[2], parts[1]));
            return(TrapShackScreenFaces::RenderLayout(layout, QSize(spec.width, spec.height), spec.shape == aio::ScreenShape::Circle, QColor("#" + parts[3]), values, true));
        }

        const bool kept       = parts[1].startsWith("saved-");
        const bool ready_made = kept || parts[1].startsWith("template-");
        if(parts[1] == "custom" || ready_made)
        {
            const QSize       size(spec.width, spec.height);
            const QJsonObject layout = kept       ? saved.at(parts[1].mid(6).toInt()).toObject()
                                                  : ready_made ? Layout(TrapShackScreenFaces::Templates(size, Cooling()).value(parts[1].mid(9).toInt()).toMap())
                                                  : drafts.value(parts[2], cooler.value("layout").toObject());
            const QImage      under  = ready_made || bare.contains(parts[2]) ? QImage() : behind.value(parts[2]);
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
        /* Never larger than drawn; a side that isn't given follows the other */
        const QSize within(requested.width() > 0 ? qMin(requested.width(), image.width()) : image.width(), requested.height() > 0 ? qMin(requested.height(), image.height()) : image.height());
        image = image.scaled(within, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return(image);
}
