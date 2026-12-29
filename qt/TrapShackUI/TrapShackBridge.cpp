/*---------------------------------------------------------*\
| TrapShackBridge.cpp                                       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackBridge.h"
#include "TrapShackDeviceUpdate.h"
#include "TrapShackEyedropper.h"
#include "TrapShackGlowPreview.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QDateTime>
#include <QUrl>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QSaveFile>
#include "TrapShackConflicts.h"
#include "TrapShackCovered.h"
#include "TrapShackGames.h"
#include "TrapShackPrograms.h"
#include "TrapShackDiagnostics.h"
#include "TrapShackScreens.h"
#include "TrapShackWindow.h"
#include "TrapShackLightingPage.h"
#include "TrapShackFansPage.h"
#include "TrapShackDevicesPage.h"
#include "TrapShackDeviceView.h"
#include "TrapShackProfilesPage.h"
#include "TrapShackLighting.h"
#include "TrapShackHeat.h"
#include "TrapShackNames.h"
#include "TrapShackPeripherals.h"
#include "TrapShackTheme.h"

#include <algorithm>
#include <thread>
#include "TrapShackSmokeTest.h"
#include "TrapShackUpdater.h"
#include "RGBController.h"
#include "ResourceManager.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QSettings>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QJsonObject>
#include <QtMath>
#include <QJSEngine>
#include <QPointer>

#ifdef _WIN32
#include <windows.h>
#endif

TrapShackBridge::TrapShackBridge(TrapShackWindow* parent_window) : QObject(parent_window)
{
    window = parent_window;

    connect(window->LightingPage(), &TrapShackLightingPage::LookChanged, this, [this]() { Tell(&TrapShackBridge::lookChanged); });
    connect(TrapShackTheme::Get(),  &TrapShackTheme::AccentChanged,      this, [this](const QColor&) { Tell(&TrapShackBridge::lookChanged); });
    connect(window,                 &TrapShackWindow::DevicesChanged,    this, [this]() { Tell(&TrapShackBridge::devicesChanged); });
    connect(window,                 &TrapShackWindow::ServiceStateChanged, this, &TrapShackBridge::statusChanged);
    connect(window,                 &TrapShackWindow::UpdateStateChanged,  this, &TrapShackBridge::statusChanged);
    connect(window->LightingPage(), &TrapShackLightingPage::TargetsChanged, this, [this]() { Tell(&TrapShackBridge::targetsChanged); });
    connect(window,                 &TrapShackWindow::DevicesChanged,    this, [this]() { Tell(&TrapShackBridge::targetsChanged); });
    connect(window->DevicesPage(),  &TrapShackDevicesPage::NoticesChanged, this, &TrapShackBridge::noticesChanged);
    connect(window->LightingPage(), &TrapShackLightingPage::FindingChanged, this, &TrapShackBridge::findingChanged);
    connect(window,                 &TrapShackWindow::ProfilesChanged,   this, [this]() { Tell(&TrapShackBridge::profilesChanged); });
    connect(window,                 &TrapShackWindow::ProfilesChanged,   this, [this]() { Tell(&TrapShackBridge::lookChanged); });
    connect(window,                 &TrapShackWindow::FrameStateChanged, this, &TrapShackBridge::frameChanged);
    connect(window->DevicesPage(), &TrapShackDevicesPage::DeviceOpened, this, [this]()
    {
        if(TrapShackDeviceView* view = window->DevicesPage()->OpenView())
        {
            connect(view, &TrapShackDeviceView::AppStateChanged, this, &TrapShackBridge::deviceChanged);
        }
        emit deviceChanged();
    });
    connect(window, &TrapShackWindow::DevicesChanged, this, &TrapShackBridge::deviceChanged);
    connect(window, &TrapShackWindow::ServiceStateChanged, this, &TrapShackBridge::settingsChanged);
    connect(window, &TrapShackWindow::DevicesChanged, this, [this]() { conflicts_valid = false; Tell(&TrapShackBridge::conflictsChanged); Tell(&TrapShackBridge::firmwareChanged); });
    connect(window, &TrapShackWindow::DetectionStateChanged, this, [this](bool running, int, QString)
    {
        if(!running && rescan_again)
        {
            rescan_again = false;
            rescan();
            return;
        }
        if(!running)
        {
            Tell(&TrapShackBridge::peripheralsChanged);
        }
        if(!running && rescan_toast)
        {
            rescan_toast = false;
            Tell(&TrapShackBridge::devicesChanged);
            int count = (int)window->Controllers().size();
            emit toast(count == 1 ? QString("Found 1 device") : QString("Found %1 devices").arg(count));
        }
    });
    connect(window, &TrapShackWindow::NewDevices,          this, &TrapShackBridge::toast);
    connect(window, &TrapShackWindow::UpdateStateChanged,  this, &TrapShackBridge::settingsChanged);
    connect(TrapShackTheme::Get(), &TrapShackTheme::AccentChanged, this, &TrapShackBridge::settingsChanged);
    connect(window->FansPage(),     &TrapShackFansPage::StatusChanged,   this, [this]() { Tell(&TrapShackBridge::fansChanged); });

    connect(window->FansPage(),     &TrapShackFansPage::SensorsRead,     this, &TrapShackBridge::sensorsRead);
    connect(window->FansPage(),     &TrapShackFansPage::DayArrived,      this, &TrapShackBridge::dayArrived);
    connect(window->Games(),        &TrapShackGames::Changed,            this, [this]() { Tell(&TrapShackBridge::profilesChanged); });
    connect(window->Games(),        &TrapShackGames::Told,               this, &TrapShackBridge::toast);

    /* Anything a profile holds: is it still as it was saved? */
    edited_soon.setSingleShot(true);
    edited_soon.setInterval(3000);
    connect(&edited_soon, &QTimer::timeout, this, [this]()
    {
        profile_edited = ProfileDiffers();
        if(profile_edited) emit profileEditedChanged();
    });
    connect(window->LightingPage(), &TrapShackLightingPage::LookChanged,    this, &TrapShackBridge::CompareProfile);
    connect(window->LightingPage(), &TrapShackLightingPage::TargetsChanged, this, &TrapShackBridge::CompareProfile);
    connect(window->FansPage(),     &TrapShackFansPage::StatusChanged,      this, &TrapShackBridge::CompareProfile);
    connect(window,                 &TrapShackWindow::ProfilesChanged,      this, &TrapShackBridge::CompareProfile);
}

bool TrapShackBridge::ProfileDiffers() const
{
    const QVariantMap look = TrapShackWindow::SavedLook(window->ActiveProfile());

    return(window->LightingPage()->LookDiffers(look) || (look.contains("fans") && window->FansPage()->FansDiffer(look.value("fans").toByteArray()))
           || (window->Screens() != nullptr && TrapShackScreens::Differ(look.value("screens").toList(), window->Screens()->Coolers())));
}

void TrapShackBridge::CompareProfile()
{
    if(ProfileDiffers() == profile_edited)
    {
        edited_soon.stop();
    }
    else if(profile_edited)
    {
        profile_edited = false;
        emit profileEditedChanged();
    }
    else if(!edited_soon.isActive())
    {
        edited_soon.start();
    }
}

/*---------------------------------------------------------*\
| Lists for the interface                                   |
\*---------------------------------------------------------*/
QJSValue TrapShackBridge::Script(const char* name, const std::function<QVariant()>& make) const
{
    auto kept = scripts.constFind(name);

    if(kept != scripts.constEnd())
    {
        return(*kept);
    }

    if(engine == nullptr)
    {
        return(QJSValue());
    }

    QJSValue value = engine->toScriptValue(make());
    scripts.insert(name, value);
    return(value);
}

/* Lists belong to the engine they were made for */
void TrapShackBridge::SetEngine(QJSEngine* now)
{
    scripts.clear();
    engine = now;
}

/* The interface reads a list again before anything connected to the signal
   runs, so the old lists go first */
void TrapShackBridge::Tell(void (TrapShackBridge::*changed)())
{
    static const struct { void (TrapShackBridge::*changed)(); const char* list; } kept[] =
    {
        { &TrapShackBridge::lookChanged,        "accentPalette" },
        { &TrapShackBridge::lookChanged,        "recentColors"  },
        { &TrapShackBridge::effectsChanged,     "effects"       },
        { &TrapShackBridge::quickLooksChanged,  "quickLooks"    },
        { &TrapShackBridge::targetsChanged,     "targets"       },
        { &TrapShackBridge::profilesChanged,    "profiles"      },
        { &TrapShackBridge::devicesChanged,     "devices"       },
        { &TrapShackBridge::peripheralsChanged, "peripherals"   },
        { &TrapShackBridge::fansChanged,        "fans"          },
        { &TrapShackBridge::conflictsChanged,   "conflicts"     },
        { &TrapShackBridge::firmwareChanged,    "firmware"      },
    };

    for(const auto& entry : kept)
    {
        if(entry.changed == changed)
        {
            scripts.remove(entry.list);
        }
    }
    emit (this->*changed)();
}

QJSValue TrapShackBridge::AccentPaletteScript() const   { return(Script("accentPalette", [this]() { return(QVariant(AccentPalette())); })); }
QJSValue TrapShackBridge::EffectsScript() const         { return(Script("effects", [this]() { return(QVariant(Effects())); })); }
QJSValue TrapShackBridge::QuickColorsScript() const     { return(Script("quickColors", [this]() { return(QVariant(QuickColors())); })); }
QJSValue TrapShackBridge::RecentColorsScript() const    { return(Script("recentColors", [this]() { return(QVariant(RecentColors())); })); }
QJSValue TrapShackBridge::TargetsScript() const         { return(Script("targets", [this]() { return(QVariant(Targets())); })); }
QJSValue TrapShackBridge::QuickLooksScript() const      { return(Script("quickLooks", [this]() { return(QVariant(QuickLooks())); })); }
QJSValue TrapShackBridge::ProfilesScript() const        { return(Script("profiles", [this]() { return(QVariant(Profiles())); })); }
QJSValue TrapShackBridge::DevicesScript() const         { return(Script("devices", [this]() { return(QVariant(Devices())); })); }
QJSValue TrapShackBridge::PeripheralsScript() const     { return(Script("peripherals", [this]() { return(QVariant(Peripherals())); })); }
QJSValue TrapShackBridge::FansScript() const            { return(Script("fans", [this]() { return(QVariant(Fans())); })); }
QJSValue TrapShackBridge::AccentPresetsScript() const   { return(Script("accentPresets", [this]() { return(QVariant(AccentPresets())); })); }
QJSValue TrapShackBridge::ConflictsScript() const       { return(Script("conflicts", [this]() { return(QVariant(Conflicts())); })); }

/*---------------------------------------------------------*\
| Look                                                      |
\*---------------------------------------------------------*/
QColor TrapShackBridge::Accent() const
{
    TrapShackLightingPage*  page   = window->LightingPage();
    const TrapShackEffect&  effect = TrapShackLighting::Effect(page->CurrentEffect());

    if(TrapShackTheme::MatchLighting() && page->IsOn())
    {
        if(effect.uses_color)      return(TrapShackTheme::Readable(page->CurrentColor()));
        if(effect.has_scene_color) return(TrapShackTheme::Readable(QColor(RGBGetRValue(effect.scene_color), RGBGetGValue(effect.scene_color), RGBGetBValue(effect.scene_color))));
    }

    return(TrapShackTheme::Get()->Accent());
}

int     TrapShackBridge::Effect() const     { return(window->LightingPage()->CurrentEffect()); }
QColor  TrapShackBridge::Color() const      { return(window->LightingPage()->CurrentColor()); }
int     TrapShackBridge::Brightness() const { return(window->LightingPage()->CurrentBrightness()); }
int     TrapShackBridge::Speed() const      { return(window->LightingPage()->CurrentSpeed()); }
bool    TrapShackBridge::IsOn() const       { return(window->LightingPage()->IsOn()); }
QString TrapShackBridge::LookTitle() const  { return(window->LightingPage()->LookTitle()); }


bool TrapShackBridge::UsesColor() const { return(TrapShackLighting::Effect(Effect()).uses_color); }
bool TrapShackBridge::Reverse() const       { return(window->LightingPage()->Reverse()); }
bool TrapShackBridge::UsesDirection() const { return(TrapShackLighting::HasDirection(Effect())); }
QColor TrapShackBridge::Second() const      { return(window->LightingPage()->TwoColors() ? window->LightingPage()->SecondColor() : QColor(Qt::transparent)); }
bool TrapShackBridge::TakesSecond() const   { return(TrapShackLighting::TakesSecond(Effect())); }
bool TrapShackBridge::UsesSpeed() const { return(TrapShackLighting::Effect(Effect()).uses_speed); }

static const char* const STARRED       = "lighting/starred";
static const char* const STARRED_LOOKS = "lighting/starred_looks";

static void Star(const char* list, const QString& which, bool on)
{
    QStringList starred = TrapShackTheme::Settings()->value(list).toStringList();

    starred.removeAll(which);
    if(on)
    {
        starred.append(which);
    }

    TrapShackTheme::Settings()->setValue(list, starred);
}

void TrapShackBridge::starEffect(int effect, bool on)
{
    Star(STARRED, QString::number(effect), on);
    Tell(&TrapShackBridge::effectsChanged);
}

void TrapShackBridge::starLook(int index, bool on)
{
    const QVariantList looks = TrapShackProfilesPage::QuickLooks();

    if(index >= 0 && index < looks.size())
    {
        Star(STARRED_LOOKS, looks[index].toMap().value("name").toString(), on);
        Tell(&TrapShackBridge::quickLooksChanged);
    }
}

QVariantList TrapShackBridge::Effects() const
{
    /* The best known first; the rest follow as they come */
    static const std::vector<int> first { EFFECT_STATIC, EFFECT_BREATHING, EFFECT_RAINBOW, EFFECT_GRADIENT, EFFECT_WAVE, EFFECT_RIPPLE, EFFECT_CHASE, EFFECT_METEOR,
                                          EFFECT_COMET, EFFECT_AURORA, EFFECT_HEARTBEAT, EFFECT_RAIN, EFFECT_SCANNER, EFFECT_FLASH, EFFECT_SPECTRUM };
    std::vector<int> order = first;
    for(int id = 0; id < EFFECT_COUNT; id++)
    {
        if(std::find(first.begin(), first.end(), id) == first.end()) order.push_back(id);
    }

    /* Favorites before all of them */
    const QStringList starred    = TrapShackTheme::Settings()->value(STARRED).toStringList();
    const auto        is_starred = [&starred](int id) { return(starred.contains(QString::number(id))); };
    std::stable_partition(order.begin(), order.end(), is_starred);

    QVariantList list;

    for(int id : order)
    {
        const TrapShackEffect& effect = TrapShackLighting::Effect(id);
        if(effect.group == EFFECT_GROUP_NONE)
        {
            continue;
        }

        QVariantMap item;
        item["id"]          = effect.id;
        item["name"]        = QString::fromStdString(effect.name);
        item["starred"]     = is_starred(id);
        item["description"] = QString::fromStdString(effect.description);
        item["scene"]       = (effect.group == EFFECT_GROUP_SCENE) || !effect.uses_color;
        list.append(item);
    }

    return(list);
}

QVariantList TrapShackBridge::QuickColors() const
{
    QVariantList list;

    for(const QPair<QString, QColor>& pick : TrapShackLightingPage::QuickColors())
    {
        QVariantMap item;
        item["name"]  = pick.first;
        item["color"] = pick.second;
        list.append(item);
    }

    return(list);
}

/*---------------------------------------------------------*\
| Devices                                                   |
\*---------------------------------------------------------*/
static QString DeviceKind(device_type type)
{
    switch(type)
    {
        case DEVICE_TYPE_MOTHERBOARD:   return("board");
        case DEVICE_TYPE_DRAM:          return("ram");
        case DEVICE_TYPE_GPU:           return("gpu");
        case DEVICE_TYPE_COOLER:        return("cooler");
        case DEVICE_TYPE_LEDSTRIP:      return("strip");
        case DEVICE_TYPE_KEYBOARD:
        case DEVICE_TYPE_KEYPAD:        return("keyboard");
        case DEVICE_TYPE_MOUSE:         return("mouse");
        case DEVICE_TYPE_MOUSEMAT:      return("mousemat");
        case DEVICE_TYPE_HEADSET:
        case DEVICE_TYPE_HEADSET_STAND: return("headset");
        case DEVICE_TYPE_GAMEPAD:       return("gamepad");
        case DEVICE_TYPE_SPEAKER:       return("speaker");
        case DEVICE_TYPE_MICROPHONE:    return("mic");
        case DEVICE_TYPE_CASE:          return("case");
        case DEVICE_TYPE_MONITOR:       return("monitor");
        case DEVICE_TYPE_LAPTOP:        return("laptop");
        case DEVICE_TYPE_LIGHT:         return("light");
        case DEVICE_TYPE_STORAGE:       return("storage");
        default:                        return("other");
    }
}

static QString KindLabel(const QString& kind)
{
    static const QMap<QString, QString> labels =
    {
        { "board", "Motherboard" }, { "ram", "Memory" }, { "gpu", "Graphics Card" }, { "cooler", "Cooler" },
        { "strip", "Lighting" }, { "keyboard", "Keyboard" }, { "mouse", "Mouse" }, { "mousemat", "Mousepad" },
        { "headset", "Headset" }, { "gamepad", "Controller" }, { "speaker", "Speaker" }, { "mic", "Microphone" },
        { "case", "Case" }, { "monitor", "Monitor" }, { "laptop", "Laptop" }, { "light", "Light" }, { "storage", "Storage" }, { "keypad", "Keypad" }
    };
    return(labels.value(kind, "Device"));
}

/*---------------------------------------------------------*\
| What each device is called on screen, in their order: the |
| name you gave it, or what it is, numbered when there are  |
| several                                                   |
\*---------------------------------------------------------*/
static QStringList Titles(const std::vector<RGBController*>& controllers)
{
    QStringList        titles;
    QMap<QString, int> number;

    for(RGBController* controller : controllers)
    {
        QString label = KindLabel(DeviceKind(controller->GetDeviceType()));
        int     place = ++number[label];
        titles.append(TrapShackNames::HasCustomName(controller) ? TrapShackNames::Name(controller) : QString("%1 %2").arg(label).arg(place));
    }
    for(int i = 0; i < titles.size(); i++)
    {
        QString label = KindLabel(DeviceKind(controllers[i]->GetDeviceType()));
        if(number[label] == 1 && !TrapShackNames::HasCustomName(controllers[i])) titles[i] = label;
    }

    return(titles);
}

QVariantList TrapShackBridge::Devices() const
{
    QVariantList list;
    int          index  = 0;
    QStringList  titles = Titles(window->Controllers());

    for(RGBController* controller : window->Controllers())
    {
        QString kind = DeviceKind(controller->GetDeviceType());

        QVariantMap item;
        item["title"]  = titles[index];
        item["index"]  = index++;
        item["name"]   = TrapShackNames::Name(controller);
        item["vendor"] = QString::fromStdString(controller->GetVendor());
        item["kind"]   = kind;
        item["type"]   = KindLabel(kind);
        item["leds"]   = (int)controller->GetLEDCount();
        item["findable"] = TrapShackBlink::Mode(controller) >= 0;
        list.append(item);
    }

    return(list);
}

int TrapShackBridge::Finding() const
{
    const std::vector<RGBController*> all = window->Controllers();
    const auto                        at  = std::find(all.begin(), all.end(), window->LightingPage()->Finding());

    return(at == all.end() ? -1 : (int)(at - all.begin()));
}

void TrapShackBridge::findDevice(int index)
{
    const std::vector<RGBController*> all = window->Controllers();

    if(index == Finding())
    {
        window->LightingPage()->StopFinding();
    }
    else if(index >= 0 && index < (int)all.size() && !window->IsDetecting())
    {
        window->LightingPage()->Find(all[index]);
    }
}

QVariantList TrapShackBridge::Notices() const
{
    QVariantList list;
    for(const TrapShackDevicesPage::Notice& notice : window->DevicesPage()->Notices())
    {
        list.append(QVariantMap { { "text", notice.text }, { "action", notice.run ? notice.action : QString() } });
    }
    return(list);
}

void TrapShackBridge::refreshNotices()  { window->DevicesPage()->RefreshNotices(); }
void TrapShackBridge::openPairing()     { window->DevicesPage()->ShowPairing(); }
void TrapShackBridge::openSmartLights() { window->DevicesPage()->ShowSmartLights(); }

void TrapShackBridge::runNotice(const QString& text)
{
    for(const TrapShackDevicesPage::Notice& notice : window->DevicesPage()->Notices())
    {
        if(notice.text == text && notice.run)
        {
            const std::function<void()> run = notice.run;      /* the list is made anew meanwhile */
            run();
            return;
        }
    }
}

int TrapShackBridge::DeviceCount() const
{
    return((int)window->Controllers().size());
}

/*---------------------------------------------------------*\
| Keyboards, mice and the like                              |
\*---------------------------------------------------------*/
static QString Brand(const QString& name)
{
    static const QStringList two_words = { "Attack Shark", "Cooler Master", "Dark Project", "Das Keyboard", "Raspberry Pi", "Red Square", "Turtle Beach" };

    for(const QString& brand : two_words)
    {
        if(name.startsWith(brand)) return(brand);
    }

    QString first = name.section(' ', 0, 0);
    return(first == "Asus" ? QString("ASUS") : first == "HID" ? QString("Other") : first);
}

QVariantList TrapShackBridge::Peripherals() const
{
    QVariantList list;

    for(const TrapShackPeripherals::Entry& entry : TrapShackPeripherals::List())
    {
        QString name = QString::fromStdString(entry.name);

        QVariantMap item;
        item["name"]  = name;
        item["brand"] = Brand(name);
        item["type"]  = KindLabel(QString::fromStdString(entry.kind));
        item["on"]    = entry.on;
        item["found"] = entry.found;
        list.append(item);
    }

    return(list);
}

void TrapShackBridge::setPeripheral(const QString& name, bool on)
{
    TrapShackPeripherals::Set(name.toStdString(), on);
    Tell(&TrapShackBridge::peripheralsChanged);

    /* A scan already under way may have passed it by */
    if(rescan_toast || window->IsDetecting())
    {
        rescan_again = true;
    }
    else
    {
        rescan();
    }
}

/*---------------------------------------------------------*\
| Fans                                                      |
\*---------------------------------------------------------*/
static QVariantList CurveList(const QJsonArray& points)
{
    QVariantList curve;
    for(const QJsonValue& point : points)
    {
        const QJsonArray pair = point.toArray();
        if(pair.size() == 2) curve.append(QVariantMap({ { "t", pair[0].toDouble() }, { "p", pair[1].toDouble() } }));
    }
    return(curve);
}

QVariantList TrapShackBridge::Fans() const
{
    QVariantList list;
    QJsonArray   fans = window->FansPage()->LastStatus().value("fans").toArray();
    const bool   live = window->FansPage()->UnavailableTitle().isEmpty();

    for(const QJsonValue& value : fans)
    {
        QJsonObject fan = value.toObject();

        /* Headers with nothing plugged in */
        bool connected = fan.value("gpu").toBool() || !fan.value("has_rpm").toBool() || (fan.value("rpm").toDouble() > 0)
                      || fan.value("ever_spun").toBool(true);
        if(!connected)
        {
            continue;
        }

        QVariantMap item;
        item["id"]       = fan.value("id").toString();
        item["name"]     = fan.value("name").toString();
        item["autoName"] = fan.value("auto_name").toString();
        item["hardware"] = fan.value("hardware").toString();
        item["rpm"]      = live ? fan.value("rpm").toDouble(-1) : -1.0;
        item["hasRpm"]   = fan.value("has_rpm").toBool(true);
        item["percent"]  = live ? fan.value("percent").toDouble(-1) : -1.0;
        item["gpu"]      = fan.value("gpu").toBool();
        item["pump"]     = fan.value("pump").toBool();
        item["role"]     = fan.value("role").toString();        /* fans | radiator | pump | vrm | aio */
        item["part"]     = fan.value("part").toBool();          /* a pump or VRM fan: it has its own switch */
        item["on"]       = fan.value("on").toBool();
        item["plug"]     = fan.value("plug").toBool();          /* the user can say what is on it */
        item["unnamed"]  = fan.value("unnamed").toBool();
        item["floor"]    = qCeil(fan.value("floor").toDouble(20));
        item["level"]    = fan.value("level").toDouble(0);
        item["cardAuto"] = fan.value("card_auto").toBool();
        item["driven"]   = fan.value("software").toBool();
        item["mode"]     = fan.value("mode").toString();
        item["preset"]   = fan.value("preset").toString();
        item["ownSwitch"] = fan.value("own_switch").toBool();
        item["source"]   = fan.value("source").toString();
        item["fixed"]    = fan.value("fixed").toDouble(50);

        item["curve"]    = CurveList(fan.value("curve").toArray());
        item["shape"]    = CurveList(fan.value("shape").toArray());     /* a pump's or VRM fan's, on its preset */
        list.append(item);
    }

    /*-----------------------------------------------------*\
    | In the order you put them in (new fans at the end)    |
    \*-----------------------------------------------------*/
    QStringList order = TrapShackTheme::Settings()->value("fans/order").toStringList();
    auto        place = [&order](const QVariant& fan)
    {
        int at = order.indexOf(fan.toMap().value("id").toString());
        return(at < 0 ? order.size() : at);
    };
    std::stable_sort(list.begin(), list.end(), [&place](const QVariant& a, const QVariant& b) { return(place(a) < place(b)); });

    return(list);
}

/*---------------------------------------------------------*\
| Move a fan one place up (-1) or down (+1) among its own   |
| kind: a cooler's parts together, fans with fans           |
\*---------------------------------------------------------*/
void TrapShackBridge::moveFan(const QString& id, int step)
{
    QVariantList fans = Fans();
    QStringList  order;
    int          from = -1;

    for(const QVariant& fan : fans)
    {
        if(fan.toMap().value("id").toString() == id) from = order.size();
        order.append(fan.toMap().value("id").toString());
    }

    if(from < 0 || (step != -1 && step != 1))
    {
        return;
    }

    const bool part = fans[from].toMap().value("part").toBool();
    for(int to = from + step; to >= 0 && to < order.size(); to += step)
    {
        if(fans[to].toMap().value("part").toBool() == part)
        {
            order.swapItemsAt(from, to);
            TrapShackTheme::Settings()->setValue("fans/order", order);
            Tell(&TrapShackBridge::fansChanged);
            return;
        }
    }
}

void TrapShackBridge::renameFan(const QString& id, const QString& name)
{
    QJsonObject changes;
    changes["name"] = name.trimmed().left(40);     /* empty: back to its own name */
    window->FansPage()->SendFanFromApp(id, changes);
}

QString TrapShackBridge::FanPreset() const   { return(window->FansPage()->LastStatus().value("preset").toString("balanced")); }
bool    TrapShackBridge::FansEnabled() const { return(window->FansPage()->LastStatus().value("enabled").toBool(true)); }
bool    TrapShackBridge::FanSync() const     { return(window->FansPage()->LastStatus().value("sync_rpm").toBool(false)); }
QString TrapShackBridge::CpuName() const     { return(window->FansPage()->LastStatus().value("cpu_name").toString()); }
QString TrapShackBridge::GpuName() const     { return(window->FansPage()->LastStatus().value("gpu_name").toString()); }
QString TrapShackBridge::FansProblem() const     { return(window->FansPage()->UnavailableTitle()); }
QString TrapShackBridge::FansProblemText() const { return(window->FansPage()->UnavailableText()); }
QString TrapShackBridge::FansAction() const      { return(window->FansPage()->UnavailableAction()); }
void    TrapShackBridge::fixFans()               { window->FansPage()->FixUnavailable(); }
QString TrapShackBridge::FansNote() const        { return(window->FansPage()->LastStatus().value("error").toString()); }

/* A reading of the fan engine; -1: none. What it last said is no reading once it has stopped answering */
double TrapShackBridge::Reading(const char* name) const
{
    return(window->FansPage()->UnavailableTitle().isEmpty() ? window->FansPage()->LastStatus().value(name).toDouble(-1.0) : -1.0);
}

double TrapShackBridge::CpuTemp() const     { return(Reading("cpu")); }
double TrapShackBridge::GpuTemp() const     { return(Reading("gpu")); }
double TrapShackBridge::CpuLoad() const     { return(Reading("cpu_load")); }
double TrapShackBridge::GpuLoad() const     { return(Reading("gpu_load")); }
double TrapShackBridge::CpuPower() const    { return(Reading("cpu_power")); }
double TrapShackBridge::GpuPower() const    { return(Reading("gpu_power")); }
double TrapShackBridge::LiquidTemp() const  { return(Reading("liquid")); }
double TrapShackBridge::VrmTemp() const     { return(Reading("vrm")); }
QVariantMap TrapShackBridge::Tuning() const { return(window->FansPage()->LastStatus().value("tuning").toObject().toVariantMap()); }

/*---------------------------------------------------------*\
| Memory in use, from Windows itself                        |
\*---------------------------------------------------------*/
static double Memory(bool total)
{
#ifdef _WIN32
    MEMORYSTATUSEX status = {};
    status.dwLength       = sizeof(status);
    if(GlobalMemoryStatusEx(&status))
    {
        return((total ? status.ullTotalPhys : status.ullTotalPhys - status.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0));
    }
#else
    (void)total;
#endif
    return(-1.0);
}

double TrapShackBridge::MemoryUsed() const  { return(Memory(false)); }
double TrapShackBridge::MemoryTotal() const { return(Memory(true)); }

/*---------------------------------------------------------*\
| App                                                       |
\*---------------------------------------------------------*/
bool    TrapShackBridge::ServiceOn() const     { return(window->IsServiceMode()); }
QString TrapShackBridge::Version() const
{
    const QString version = TrapShackUpdater::CurrentVersion();
    return(version == "0" ? QString("Development build") : QString("Version ") + version);
}
QString TrapShackBridge::UpdateVersion() const { return(window->GetUpdateState() == TrapShackWindow::UPDATE_AVAILABLE ? window->UpdateVersion() : QString()); }

void TrapShackBridge::SetHealth(const QString& text, const QString& action, const QString& second)
{
    if(text == health_text && action == health_action && second == health_second)
    {
        return;
    }

    health_text   = text;
    health_action = action;
    health_second = second;
    emit healthChanged();
}

/*---------------------------------------------------------*\
| Actions                                                   |
\*---------------------------------------------------------*/
void TrapShackBridge::applyColor(const QColor& color)   { window->LightingPage()->ApplyQuickColor(color); }
void TrapShackBridge::applyEffect(int effect)           { window->LightingPage()->ApplyEffectId(effect); }
void TrapShackBridge::setBrightness(int value)          { window->LightingPage()->SetBrightness(value); }
void TrapShackBridge::setTwoColors(bool on)             { window->LightingPage()->SetTwoColors(on); }
void TrapShackBridge::setSecond(const QColor& color, bool settled) { window->LightingPage()->SetSecondColor(color, settled); }
void TrapShackBridge::swapColors()                     { window->LightingPage()->SwapColors(); }
void TrapShackBridge::pickFromScreen(const QString& who)
{
    eyedrops_for = who;
    if(eyedropper == nullptr)
    {
        eyedropper = new TrapShackEyedropper(this);
        connect(eyedropper, &TrapShackEyedropper::Picked, this, [this](const QColor& color) { emit screenPicked(eyedrops_for, color); });
    }
    eyedropper->Start();
}

void TrapShackBridge::pickColor(const QColor& color)    { window->LightingPage()->PickColorLive(color); }
QVariantMap TrapShackBridge::heat(const QString& kind, double celsius) const
{
    const TrapShackHeat::Scale* scale = TrapShackHeat::Of(kind.toStdString());

    if(scale == nullptr)
    {
        return(QVariantMap());
    }

    const auto paint = [](const TrapShackHeat::Colour& colour) { return(QColor(colour.r, colour.g, colour.b)); };
    return(QVariantMap { { "color", paint(TrapShackHeat::Calm(*scale, celsius)) }, { "screen", paint(TrapShackHeat::Paint(*scale, celsius)) }, { "word", TrapShackHeat::Word(*scale, celsius) }, { "warm", scale->warm }, { "hot", scale->hot } });
}

void TrapShackBridge::setTarget(const QString& key, bool included) { window->LightingPage()->SetDeviceIncluded(key, included); }
QStringList TrapShackBridge::RecentColors() const       { return(window->LightingPage()->RecentColors()); }

QVariantList TrapShackBridge::Targets() const
{
    QVariantList list;
    QStringList  titles = Titles(window->Controllers());

    for(RGBController* controller : window->Controllers())
    {
        QString key = QString::fromStdString(TrapShackLighting::ControllerKey(controller));

        QVariantMap item;
        item["key"]      = key;
        item["name"]     = titles[list.size()];
        item["kind"]     = DeviceKind(controller->GetDeviceType());
        item["included"] = window->LightingPage()->DeviceIncluded(key);
        list.append(item);
    }

    return(list);
}

/* How many follow the main look, in words */
QString TrapShackBridge::LitDevices() const
{
    int count = 0;
    for(RGBController* controller : window->Controllers())
    {
        count += window->LightingPage()->DeviceIncluded(QString::fromStdString(TrapShackLighting::ControllerKey(controller)));
    }
    return(count == 1 ? QString("1 device") : QString("%1 devices").arg(count));
}

/* Saying it was applied to none helps nobody */
void TrapShackBridge::TellLook(const QString& what)
{
    const QString lit = LitDevices();
    if(lit == "0 devices") emit problem("No device is ticked in RGB Lighting, so nothing changed");
    else                   emit toast(what + " applied to " + lit);
}

QVariantList TrapShackBridge::QuickLooks() const
{
    const QStringList starred = TrapShackTheme::Settings()->value(STARRED_LOOKS).toStringList();
    QVariantList      looks   = TrapShackProfilesPage::QuickLooks();

    for(int index = 0; index < looks.size(); index++)
    {
        QVariantMap look = looks[index].toMap();
        look["index"]    = index;
        look["starred"]  = starred.contains(look.value("name").toString());
        looks[index]     = look;
    }

    std::stable_partition(looks.begin(), looks.end(), [](const QVariant& look) { return(look.toMap().value("starred").toBool()); });
    return(looks);
}

bool TrapShackBridge::CanUndoLook() const               { return(window->LightingPage()->CanUndo()); }
void TrapShackBridge::undoLook()                        { window->LightingPage()->Undo(); }
void TrapShackBridge::applyQuickLook(int index)         { window->ProfilesPage()->ApplyQuickLook(index); TellLook("Look"); }
void TrapShackBridge::applyProfile(const QString& name)
{
    const QString left = window->ApplyProfile(name.toStdString());
    emit toast(left.isEmpty() ? QString("%1 applied").arg(name) : QString("%1 applied. %2").arg(name, left));
}

void TrapShackBridge::deleteProfile(const QString& name){ window->DeleteProfile(name.toStdString()); emit toast(QString("%1 deleted").arg(name)); }

void TrapShackBridge::copyProfile(const QString& name)
{
    QString           error;
    const std::string copy = window->CopyProfile(name.toStdString(), &error);
    if(copy.empty()) emit problem(error);
    else             emit toast(QString("%1 saved").arg(QString::fromStdString(copy)));
}

QVariantList TrapShackBridge::openPrograms() const
{
    QVariantList list;
    for(const QVariant& entry : TrapShackPrograms::Open())
    {
        QVariantMap program = entry.toMap();
        program["name"]     = TrapShackGames::Called(program.value("program").toString());
        list.append(program);
    }
    return(list);
}

void TrapShackBridge::addGame(const QString& profile, const QString& program)
{
    window->Games()->Add(profile, program);
}

void TrapShackBridge::browseGame(const QString& profile)
{
    const QString file = QFileDialog::getOpenFileName(window, "Choose the game or app", QString(), "Games and apps (*.exe)");
    if(!file.isEmpty()) addGame(profile, QFileInfo(file).fileName());
}

void TrapShackBridge::removeGame(const QString& program)
{
    window->Games()->Remove(program);
}

void TrapShackBridge::askDay()
{
    if(!Demo()) window->FansPage()->AskDay();
}

static QString ReadingsFile()
{
    return(QString::fromStdString((ResourceManager::get()->GetConfigurationDirectory() / "Readings.json").generic_u8string()));
}

QString TrapShackBridge::keptReadings() const
{
    QFile file(ReadingsFile());
    return(!Demo() && file.size() < 4 * 1024 * 1024 && file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString());
}

void TrapShackBridge::keepReadings(const QString& readings) const
{
    QSaveFile file(ReadingsFile());
    if(!Demo() && file.open(QIODevice::WriteOnly) && file.write(readings.toUtf8()) >= 0) file.commit();
}

QString TrapShackBridge::renameProfile(const QString& old_name, const QString& name)
{
    QString error;
    if(window->RenameProfile(old_name.toStdString(), name.toStdString(), &error))
    {
        emit toast(QString("Renamed to %1").arg(name.trimmed()));
        return(QString());
    }
    return(error);
}

QString TrapShackBridge::saveProfile(const QString& name, bool with_screens, bool with_fans)
{
    QString error;
    if(window->SaveCurrentAsProfile(name.trimmed().toStdString(), &error, with_screens, with_fans))
    {
        emit toast(QString("%1 saved").arg(name.trimmed()));
        return(QString());
    }
    return(error.isEmpty() ? QString("Couldn't save that profile") : error);
}

QVariantList TrapShackBridge::Profiles() const
{
    QVariantList list;
    std::string  active  = window->ActiveProfile();
    std::string  startup = window->StartupProfile();

    for(const std::string& name : window->UserProfiles())
    {
        QVariantMap item;
        item["name"]    = QString::fromStdString(name);
        item["active"]  = (name == active);
        item["startup"] = (name == startup);

        QVariantList games;
        for(const QString& program : window->Games()->Of(QString::fromStdString(name)))
        {
            games.append(QVariantMap { { "program", program }, { "name", TrapShackGames::Called(program) }, { "on", program == window->Games()->On() } });
        }
        item["games"] = games;

        const QVariantMap look = TrapShackWindow::SavedLook(name);
        item["screens"] = !look.value("screens").toList().isEmpty();
        item["fans"]    = look.contains("fans");
        item["fanPreset"] = QJsonDocument::fromJson(look.value("fans").toByteArray()).object().value("preset").toString();

        /* How it lights things. Nothing where only the engine's own file was kept */
        if(look.contains("effect"))
        {
            const TrapShackEffect& effect = TrapShackLighting::Effect(TrapShackLighting::EffectFromKey(look.value("effect").toString().toStdString()));
            item["effect"]     = effect.id;
            item["color"]      = look.value("color");
            item["brightness"] = look.value("brightness", 100);
            item["speed"]      = look.value("speed", 50);
            item["second"]     = look.value("second").toString().isEmpty() ? QString("transparent") : look.value("second").toString();
            item["reverse"]    = look.value("reverse", false);
            item["look"]       = TrapShackLightingPage::Named(effect.id, QColor(look.value("color").toString()), QColor(item["second"].toString()));
        }
        list.append(item);
    }

    return(list);
}

bool TrapShackBridge::ReducedMotion()
{
#ifdef _WIN32
    BOOL shown = TRUE;
    return(SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &shown, 0) && !shown);
#else
    return(false);
#endif
}

bool TrapShackBridge::CustomFrame() const   { return(window->CustomFrame() || TrapShackSmokeTest::Enabled()); }
bool TrapShackBridge::SoftwareRendering() const
{
    return(QQuickWindow::graphicsApi() == QSGRendererInterface::Software || qEnvironmentVariable("QT_QUICK_BACKEND") == "software");
}

bool TrapShackBridge::Maximized() const     { return(window->isMaximized()); }
bool TrapShackBridge::MaxHover() const      { return(window->MaxButtonHover()); }
/*---------------------------------------------------------*\
| The open device's page                                    |
\*---------------------------------------------------------*/
QVariantMap TrapShackBridge::Device() const
{
    QVariantMap          out;
    TrapShackDeviceView* view       = window->DevicesPage()->OpenView();
    RGBController*       controller = view ? view->Controller() : nullptr;

    if(controller == nullptr)
    {
        return(out);
    }

    std::vector<RGBController*> all   = window->Controllers();
    size_t                      place = std::find(all.begin(), all.end(), controller) - all.begin();

    out["key"]           = QString::fromStdString(TrapShackLighting::ControllerKey(controller));
    out["index"]         = (int)place;
    out["findable"]      = TrapShackBlink::Mode(controller) >= 0;
    out["name"]          = TrapShackNames::Name(controller);
    out["title"]         = place < all.size() ? Titles(all)[(int)place] : out["name"].toString();
    out["originalName"]  = TrapShackNames::OriginalName(controller);
    out["vendor"]        = QString::fromStdString(controller->GetVendor());

    QVariantList details;
    auto detail = [&details](const QString& label, const std::string& value)
    {
        if(!value.empty()) details.append(QVariantMap({ { "label", label }, { "value", QString::fromStdString(value) } }));
    };
    detail("Name",        controller->GetName());
    detail("Vendor",      controller->GetVendor());
    detail("Type",        RGBController::DeviceTypeToString(controller->GetDeviceType()));
    detail("Description", controller->GetDescription());
    detail("Version",     controller->GetVersion());
    detail("Location",    controller->GetLocation());
    detail("Serial",      controller->GetSerial());
    out["details"]       = details;
    out["canPaint"]      = view->AppCanPaint();
    out["followsLook"]   = window->LightingPage()->DeviceIncluded(QString::fromStdString(TrapShackLighting::ControllerKey(controller)));
    out["type"]          = QString::fromStdString(RGBController::DeviceTypeToString(controller->GetDeviceType()));
    out["kind"]          = DeviceKind(controller->GetDeviceType());
    out["leds"]          = (int)controller->GetLEDCount();
    out["modes"]         = view->AppModes();
    out["mode"]          = view->AppMode();
    out["modeHint"]      = view->AppModeHint();
    out["takesColor"]    = view->AppTakesColor();
    out["color"]         = view->AppColor();
    out["hasBrightness"] = view->AppHasBrightness();
    out["brightness"]    = view->AppBrightness();
    out["hasSpeed"]      = view->AppHasSpeed();
    out["speed"]         = view->AppSpeed();
    out["zones"]         = view->AppZones();
    return(out);
}

QStringList TrapShackBridge::deviceLeds() const
{
    TrapShackDeviceView* view = window->DevicesPage()->OpenView();
    return(view ? view->AppLeds() : QStringList());
}

/* What is set on a device's own page is the device's own. The main look, whose
   moving effects are drawn over everything that follows it, leaves the device
   alone until you hand it back */
TrapShackDeviceView* TrapShackBridge::OwnView()
{
    TrapShackDeviceView* view = window->DevicesPage()->OpenView();
    if(view == nullptr)
    {
        return(nullptr);
    }

    const bool followed = window->LightingPage()->DeviceIncluded(QString::fromStdString(TrapShackLighting::ControllerKey(view->Controller())));
    if(window->LightingPage()->TakeOwn(view->Controller()))
    {
        view->RefreshForMode();
    }
    if(followed)
    {
        emit deviceChanged();
        emit toast(TrapShackNames::Name(view->Controller()) + " keeps its own colors now");
    }
    return(view);
}

void TrapShackBridge::setDeviceMode(int mode)
{
    TrapShackDeviceView* view = window->DevicesPage()->OpenView();
    if(view != nullptr && view->AppMode() != mode) OwnView()->AppSelectMode(mode);
}

void TrapShackBridge::setDeviceColor(const QColor& color)   { if(TrapShackDeviceView* view = OwnView()) view->AppSetColor(color); }
void TrapShackBridge::setDeviceBrightness(int value)        { if(TrapShackDeviceView* view = OwnView()) view->AppSetBrightness(value); }
void TrapShackBridge::setDeviceSpeed(int value)             { if(TrapShackDeviceView* view = OwnView()) view->AppSetSpeed(value); }
void TrapShackBridge::paintLeds(const QVariantList& leds, const QColor& color) { if(TrapShackDeviceView* view = OwnView()) view->AppPaint(leds, color); }
void TrapShackBridge::showLeds(const QStringList& colors)   { if(TrapShackDeviceView* view = OwnView()) view->AppShowLeds(colors); }

void TrapShackBridge::followMainLook()
{
    TrapShackDeviceView* view = window->DevicesPage()->OpenView();
    if(view == nullptr || view->Controller() == nullptr)
    {
        return;
    }
    QString key = QString::fromStdString(TrapShackLighting::ControllerKey(view->Controller()));
    window->LightingPage()->SetDeviceIncluded(key, true);
    Tell(&TrapShackBridge::targetsChanged);
    emit deviceChanged();
    emit toast(TrapShackNames::Name(view->Controller()) + " follows the main look again");
}

/* Every device, so this one follows again too */
void TrapShackBridge::deviceColorEverywhere()
{
    TrapShackDeviceView* view = window->DevicesPage()->OpenView();
    if(view == nullptr)
    {
        return;
    }
    view->AppColorEverywhere();
    window->LightingPage()->SetDeviceIncluded(QString::fromStdString(TrapShackLighting::ControllerKey(view->Controller())), true);
    emit deviceChanged();
    TellLook("Color");
}

void TrapShackBridge::deviceAdvanced()
{
    if(TrapShackDeviceView* view = window->DevicesPage()->OpenView()) view->AppAdvanced();
}

void TrapShackBridge::renameDevice(const QString& name)
{
    RGBController* controller = window->DevicesPage()->OpenController();
    if(controller == nullptr) return;
    TrapShackNames::SetName(controller, name.trimmed());
    emit window->DevicesChanged();
    emit deviceChanged();
    emit toast(name.trimmed().isEmpty() ? QString("Name reset") : QString("Renamed to %1").arg(name.trimmed()));
}

/*---------------------------------------------------------*\
| Settings                                                  |
\*---------------------------------------------------------*/
QVariantMap TrapShackBridge::Settings() const
{
    QVariantMap out;
    QSettings*  ini = TrapShackTheme::Settings();

    out["accent"]          = TrapShackTheme::Get()->Accent();
    out["followLighting"]  = TrapShackTheme::MatchLighting();
    out["gpuDrawing"]      = !ini->value("ui/software", false).toBool();
    out["ownTitleBar"]     = !ini->value("ui/system_titlebar", false).toBool();
#ifdef _WIN32
    out["windows"]         = true;
#else
    out["windows"]         = false;
#endif
    out["syncEffects"]     = window->LightingPage()->SyncEnabled();
    out["fillIn"]          = window->LightingPage()->FillInEnabled();
    out["launchAtLogin"]   = window->LaunchAtLogin();
    out["keepInTray"]      = window->KeepInTray();
    out["trayIcon"]        = window->ShowsTrayIcon();
    out["setupDone"]       = ini->value("setup/done", false).toBool();
    out["autoUpdates"]     = ini->value("updates/auto", true).toBool();

    bool supported = window->ServiceSupported();
    bool busy      = supported && window->ServiceBusy();
    bool installed = supported && window->ServiceInstalled();
    bool running   = window->IsServiceMode();
    out["serviceSupported"] = supported;
    out["serviceBusy"]      = busy;
    out["serviceOn"]        = installed;
    out["serviceText"]      = busy ? QString("Waiting for Windows permission…")
                            : running ? QString("Running. Your lighting is restored at startup and after sleep.")
                            : installed ? QString("Installed but not running. It starts with Windows next time.")
                            : QString("Off. Lighting is only restored while the app is open.");

    out["version"] = Version();

    QDateTime last = ini->value("updates/last_check").toDateTime();
    QString   when;
    if(last.isValid())
    {
        qint64 minutes = last.secsTo(QDateTime::currentDateTimeUtc()) / 60;
        when = (minutes < 1) ? QString("just now") : (minutes < 60) ? QString("%1 min ago").arg(minutes)
             : (minutes < 1440) ? QString("%1 h ago").arg(minutes / 60) : last.toLocalTime().toString("MMM d");
    }

    QString text;
    QString button = "Check for Updates";
    bool    checking = false, available = false;
    switch(window->GetUpdateState())
    {
        case TrapShackWindow::UPDATE_CHECKING:  text = "Checking for a new version…"; checking = true; break;
        case TrapShackWindow::UPDATE_AVAILABLE: text = QString("TrapShack RGB %1 is ready to install.").arg(window->UpdateVersion()); button = "See What's New"; available = true; break;
        case TrapShackWindow::UPDATE_CURRENT:   text = QString("You're on the latest version%1.").arg(when.isEmpty() ? QString() : "  ·  checked " + when); break;
        case TrapShackWindow::UPDATE_FAILED:    text = QString("Couldn't check: %1.").arg(window->UpdateError()); break;
        default: text = when.isEmpty() ? QString("New versions install in about a minute and keep all your settings.") : QString("Last checked %1.").arg(when); break;
    }
    out["updateText"]      = text;
    out["updateButton"]    = button;
    out["updateChecking"]  = checking;
    out["updateAvailable"] = available;
    return(out);
}

/*---------------------------------------------------------*\
| "Match the app to my lighting" with a scene like Rainbow: |
| the accent flows slowly through the scene's own colours.  |
| The interface does the flowing; this gives it the colours |
\*---------------------------------------------------------*/
bool TrapShackBridge::AccentCycles() const
{
    TrapShackLightingPage*  page   = window->LightingPage();
    const TrapShackEffect&  effect = TrapShackLighting::Effect(page->CurrentEffect());

    return(TrapShackTheme::MatchLighting() && page->IsOn() && !effect.uses_color && AccentPalette().size() >= 2);
}

QVariantList TrapShackBridge::AccentPalette() const
{
    TrapShackLightingPage*  page   = window->LightingPage();
    int                     effect = page->CurrentEffect();
    QVariantList            list;

    if(TrapShackLighting::Effect(effect).uses_color || !page->IsOn())
    {
        return(list);
    }

    const int    count = 16;
    const double start = TrapShackGlowPreview::PosterTime(effect);
    QColor       first;
    bool         varied = false;

    for(int i = 0; i < count; i++)
    {
        /* Spread over the strip and over time, so both moving rainbows
           and whole-device colour cycles give their full range */
        QColor c = TrapShackGlowPreview::LedColor(effect, page->CurrentColor(), 100, 50, (double)i / count, start + i * 0.7, (unsigned int)i);

        if(c.value() < 38) continue;
        c = TrapShackTheme::Readable(c);

        if(!first.isValid())                 first = c;
        else if(c.rgb() != first.rgb())     varied = true;

        list.append(c);
    }

    if(!varied)
    {
        list.clear();
    }
    return(list);
}

QVariantList TrapShackBridge::AccentPresets() const
{
    QVariantList list;
    for(const TrapShackAccentPreset& preset : TrapShackTheme::Presets())
    {
        list.append(QVariantMap({ { "name", preset.name }, { "color", preset.color } }));
    }
    return(list);
}

void TrapShackBridge::setSetting(const QString& key, const QVariant& value)
{
    QSettings* ini = TrapShackTheme::Settings();
    bool       on  = value.toBool();

    if(key == "followLighting")      { TrapShackTheme::SetMatchLighting(on); Tell(&TrapShackBridge::lookChanged); }
    else if(key == "gpuDrawing")     ini->setValue("ui/software", !on);
    else if(key == "ownTitleBar")    ini->setValue("ui/system_titlebar", !on);
    else if(key == "syncEffects")    window->LightingPage()->SetSyncEnabled(on);
    else if(key == "fillIn")         window->LightingPage()->SetFillInEnabled(on);
    else if(key == "launchAtLogin")  window->SetLaunchAtLogin(on);
    else if(key == "keepInTray")     window->SetKeepInTray(on);
    else if(key == "trayIcon")       window->SetShowsTrayIcon(on);
    else if(key == "autoUpdates")    ini->setValue("updates/auto", on);
    else if(key == "serviceOn")      { if(on != window->ServiceInstalled()) window->SetServiceEnabled(on); }

    if(key == "gpuDrawing" || key == "ownTitleBar")
    {
        emit toast("Saved. Applies the next time the app opens");
    }
    emit settingsChanged();
}

void TrapShackBridge::setAccent(const QColor& color)
{
    TrapShackTheme::SetMatchLighting(false);
    TrapShackTheme::Get()->SetAccent(color);
    Tell(&TrapShackBridge::lookChanged);
    emit settingsChanged();
}

void TrapShackBridge::resetAccent()     { setAccent(TrapShackTheme::DefaultAccent()); }

void TrapShackBridge::checkUpdates()
{
    if(window->GetUpdateState() == TrapShackWindow::UPDATE_AVAILABLE) window->ShowUpdate();
    else                                                              window->CheckForUpdates(true);
}

void TrapShackBridge::collectDiagnostics()
{
    QString folder = TrapShackDiagnostics::Collect(DiagnosticsFacts());
    if(folder.isEmpty())
    {
        emit problem("Couldn't make a folder on your Desktop. Use Copy instead");
        return;
    }
    emit toast("Diagnostics saved to your Desktop");
    QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

void TrapShackBridge::openDocument(const QString& file)
{
    const QString path = QCoreApplication::applicationDirPath() + "/" + file;

    if(!QFileInfo::exists(path) || !QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
    {
        emit problem(QString("%1 couldn't be opened. It is in the folder TrapShack RGB is installed in").arg(file));
    }
}

void TrapShackBridge::copyDiagnostics()
{
    QGuiApplication::clipboard()->setText(DiagnosticsText());
    emit toast("Copied. Paste it into your message");
}

QString TrapShackBridge::DiagnosticsText() const { return(TrapShackDiagnostics::Summary(DiagnosticsFacts())); }

TrapShackDiagnostics::Facts TrapShackBridge::DiagnosticsFacts() const
{
    TrapShackDiagnostics::Facts facts;
    QString version = TrapShackUpdater::CurrentVersion();

    facts.version = (version == "0") ? QString("development build") : version;
    facts.service = window->IsServiceMode() ? QString("running, app connected to it")
                  : (window->ServiceSupported() && window->ServiceInstalled()) ? QString("installed, not running")
                  : QString("off");
    facts.fans    = window->FansPage()->LastStatus();
    facts.coolers = window->Screens() ? window->Screens()->Coolers() : QVariantList();
    facts.devices = window->Controllers();
    return(facts);
}

void TrapShackBridge::openAdvanced(const QString& which)
{
    int page = (which == "engine") ? TrapShackWindow::ADVANCED_ENGINE
             : (which == "network") ? TrapShackWindow::ADVANCED_MANUAL_DEVICES
             : (which == "supported") ? TrapShackWindow::ADVANCED_SUPPORTED_DEVICES : TrapShackWindow::ADVANCED_LOG;
    window->OpenAdvancedPage(page);
}

QVariantList TrapShackBridge::Conflicts() const
{
    /* One process snapshot per refresh, not one per binding that reads it */
    if(conflicts_valid)
    {
        return(conflicts_cache);
    }

    QStringList vendors;
    for(RGBController* controller : window->Controllers())
    {
        vendors.append(QString::fromStdString(controller->GetVendor() + " " + controller->GetName()));
    }

    QVariantList list;
    for(const TrapShackConflicts::App& app : TrapShackConflicts::Running(vendors))
    {
        QVariantMap item;
        item["id"]       = app.id;
        item["name"]     = app.name;
        item["text"]     = app.affects + " " + app.advice;
        item["ignored"]  = app.ignored;
        item["relevant"] = app.relevant;
        item["services"] = app.services.join(", ");
        item["canStop"]  = !app.services.isEmpty() || !app.processes.isEmpty();
        item["programs"] = app.processes.join(",");
        list.append(item);
    }
    conflicts_cache = list;
    conflicts_valid = true;
    return(list);
}

/*---------------------------------------------------------*\
| Firmware of fan controllers and coolers                   |
\*---------------------------------------------------------*/
QJSValue TrapShackBridge::FirmwareScript() const        { return(Script("firmware", [this]() { return(QVariant(Firmware())); })); }

static std::vector<TrapShackFirmware::Hub> ReadHubs()
{
    /* Screenshot runs have no hardware: one of each kind */
    if(TrapShackSmokeTest::Enabled())
    {
        return { { 0xA101, "UNI FAN AL", "v1.0", "sample 1" }, { 0xA102, "UNI FAN SL INF", "v1.4", "sample 2" }, { 0xA103, "UNI FAN SL V2", "v0.5", "sample 3" } };
    }
    return(TrapShackFirmware::ReadHubs());
}

void TrapShackBridge::readFirmware()
{
    if(firmware_reading)
    {
        return;
    }

    firmware_reading = true;
    ReadAsus();
    Tell(&TrapShackBridge::firmwareChanged);

    QPointer<TrapShackBridge> self(this);
    std::thread([self]()
    {
        std::vector<TrapShackFirmware::Hub> found = ReadHubs();

        QMetaObject::invokeMethod(qApp, [self, found]()
        {
            if(!self) return;
            self->hubs             = found;
            self->firmware_reading = false;
            self->Tell(&TrapShackBridge::firmwareChanged);
        }, Qt::QueuedConnection);
    }).detach();
}

/*---------------------------------------------------------*\
| What ASUS offers for its coolers, as its own update       |
| service last heard                                        |
\*---------------------------------------------------------*/
void TrapShackBridge::ReadAsus()
{
    for(const QVariant& entry : window->Screens() ? window->Screens()->Coolers() : QVariantList())
    {
        const QString key = entry.toMap().value("key").toString();
        if(TrapShackFirmware::RouteOfCooler(key.toStdString()) == TrapShackFirmware::ROUTE_ARMOURY)
        {
            asus[key] = TrapShackSmokeTest::Enabled() ? TrapShackFirmware::AsusRecord { "0108", "20261221164414" }
                                                      : TrapShackFirmware::ReadAsusRecord(key.toStdString());
        }
    }
}

/* The background service sees it through, also when the window is closed */
void TrapShackBridge::askAsus()
{
    if(window->Screens() != nullptr)
    {
        window->Screens()->AskAsus();
    }
}

void TrapShackBridge::TellAsusAnswer()
{
    QStringList standings;
    for(const QVariant& row : Firmware())
    {
        if(row.toMap().value("route").toString() == "armoury")
        {
            standings += row.toMap().value("standing").toString();
        }
    }
    emit toast(standings.contains("older") ? "ASUS has an update for your cooler" : standings.contains("current") ? "Checked with ASUS. Your cooler is up to date" : "Checked with ASUS");
}

QVariantList TrapShackBridge::Firmware() const
{
    QVariantList list;
    auto add = [&list](const QString& name, const QString& standing, const QString& text, const QString& page = QString(), const QString& update = QString(), const QString& route = "tool", const QString& ask = QString())
    {
        list.append(QVariantMap({ { "name", name }, { "standing", standing }, { "text", text }, { "page", page }, { "update", update }, { "route", route }, { "ask", ask } }));
    };

    /* Wired Lian Li controllers, which Lian Li lists versions for */
    const QString page = TrapShackFirmware::LIST_PAGE;
    for(const TrapShackFirmware::Hub& hub : hubs)
    {
        const QString name    = QString("Lian Li %1").arg(QString::fromStdString(hub.model));
        const QString has     = hub.version.empty() ? QString("Its version can't be read") : QString("Installed %1").arg(QString::fromStdString(hub.version));
        const QString listed  = QString::fromStdString(TrapShackFirmware::Listed(hub.pid));

        switch(TrapShackFirmware::StandingOf(hub))
        {
            case TrapShackFirmware::STANDING_CURRENT:
                add(name, "current", QString("%1  ·  Newest %2  ·  Lian Li's list, %3").arg(has, listed, TrapShackFirmware::LIST_READ));
                break;
            case TrapShackFirmware::STANDING_OLDER:
                add(name, "older", QString("%1  ·  Newest %2  ·  Lian Li's list, %3").arg(has, listed, TrapShackFirmware::LIST_READ), page, QString::fromStdString(hub.path));
                break;
            case TrapShackFirmware::STANDING_REVISION:
                add(name, "unknown", QString("%1  ·  Newest %2. The file on Lian Li's list is for one hardware revision, and which one you have can't be read. Ask Lian Li before updating.").arg(has, listed), page);
                break;
            case TrapShackFirmware::STANDING_UNKNOWN:
                add(name, "unknown", has + (listed.isEmpty() ? "  ·  Not on Lian Li's list" : "  ·  Newest " + listed), page);
                break;
        }
    }

    /* Coolers the service runs */
    for(const QVariant& entry : window->Screens() ? window->Screens()->Coolers() : QVariantList())
    {
        const QVariantMap cooler   = entry.toMap();
        const QString     firmware = cooler.value("firmware").toString();
        if(cooler.contains("pump_floor"))
        {
            const QString name    = cooler.value("name").toString();
            const QString key     = cooler.value("key").toString();
            const bool    armoury = TrapShackFirmware::RouteOfCooler(key.toStdString()) == TrapShackFirmware::ROUTE_ARMOURY;
            const QString before  = TrapShackTheme::Settings()->value("firmware_visit/" + key).toString();
            auto          number  = [](const QString& version) { const std::string short_one = TrapShackFirmware::AsusNumber(version.toStdString()); return(short_one.empty() ? version : QString::fromStdString(short_one)); };
            const QString has     = firmware.isEmpty() ? QString("Its version can't be read right now")
                                  : before.isEmpty() || before == firmware ? "Installed " + number(firmware)
                                                       : QString("Installed %1  ·  It had %2 before you opened Armoury Crate").arg(number(firmware), number(before));
            if(!armoury)
            {
                add(name, "unknown", has + "  ·  Updates come through the maker's own app");
                continue;
            }

            /* What ASUS last said, else what TrapShack was made with */
            const TrapShackFirmware::AsusRecord record = asus.value(key);
            const std::string newest   = record.newest.empty() ? TrapShackFirmware::KnownNewest(key.toStdString()) : record.newest;
            const QDateTime   asked    = QDateTime::fromString(QString::fromStdString(record.asked), "yyyyMMddHHmmss");
            const QDateTime   now      = QDateTime::currentDateTime();
            const QString     when     = !asked.isValid() ? QString(TrapShackFirmware::LIST_READ)
                                       : asked.date() == now.date() ? "today at " + QLocale(QLocale::English).toString(asked, "h:mm AP") : QLocale(QLocale::English).toString(asked, "MMMM d, yyyy");
            const TrapShackFirmware::Standing standing = TrapShackFirmware::StandingOfCooler(firmware.toStdString(), newest);
            const QString     compared = newest.empty() ? QString("  ·  Armoury Crate can look for a newer one")
                                                        : QString("  ·  Newest %1  ·  Checked with ASUS %2").arg(QString::fromStdString(newest), when);

            /* ASUS answers once a day; while Armoury Crate isn't paused it asks by itself */
            const QString check = window->Screens()->AsusCheck();
            const QString ask   = !cooler.value("control").toBool() || !cooler.value("pause_armoury").toBool() || !asked.isValid() ? ""
                                : check == "asking" ? "asking" : asked.secsTo(now) > 24 * 60 * 60 ? "ready" : "done";
            const QString said  = ask == "asking" ? ". Asking ASUS now. You can leave this page or close the window."
                                : ask == "ready" && check == "silent" ? ". ASUS didn't answer. Check the internet connection and try again."
                                : ask == "done" ? ". ASUS can be asked once a day." : "";

            add(name, standing == TrapShackFirmware::STANDING_CURRENT ? "current" : standing == TrapShackFirmware::STANDING_OLDER ? "older" : "unknown",
                has + compared + said,
                QString(), standing == TrapShackFirmware::STANDING_CURRENT ? QString() : key, "armoury", ask);
        }
    }

    /* The other lit fans and coolers. The wired Lian Li ones are above */
    int wireless = 0;
    for(RGBController* controller : window->Controllers())
    {
        const QString name     = QString::fromStdString(controller->GetName());
        const QString location = QString::fromStdString(controller->GetLocation());
        const QString version  = QString::fromStdString(controller->GetVersion());

        if(controller->GetDeviceType() != DEVICE_TYPE_COOLER || name.startsWith("Lian Li Uni Hub - "))
        {
            continue;
        }
        if(location.startsWith("Lian Li Wireless"))
        {
            wireless++;
            continue;
        }
        add(TrapShackNames::Name(controller), "unknown", (version.isEmpty() ? QString("Its version can't be read") : "Installed " + version) + "  ·  Updates come from the maker");
    }
    if(wireless > 0)
    {
        add("Lian Li wireless fans", "unknown", "Their version can't be read here  ·  L-Connect 3 can look for a newer one", QString(), "wireless", "lconnect");
    }

    return(list);
}

/* The page shows a cooler's version as soon as the service has read it, and how a check with ASUS goes */
void TrapShackBridge::CoolersChanged()
{
    CompareProfile();
    const QString check = window->Screens()->AsusCheck();
    QStringList   versions(check);
    for(const QVariant& cooler : window->Screens()->Coolers())
    {
        versions += cooler.toMap().value("key").toString() + " " + cooler.toMap().value("firmware").toString();
    }
    if(versions != cooler_versions)
    {
        const bool was_asking = cooler_versions.value(0) == "asking";
        cooler_versions = versions;
        ReadAsus();
        if(was_asking && check == "answered")
        {
            TellAsusAnswer();
        }
        Tell(&TrapShackBridge::firmwareChanged);
    }
}

QString TrapShackBridge::firmwareObstacle(const QString& route) const
{
    if(route == "tool")
    {
        const int wired = TrapShackSmokeTest::Enabled() ? (int)hubs.size() : TrapShackFirmware::WiredNow();

        if(wired < 1)
        {
            return("TrapShack can't tell which Lian Li controllers are connected. Refresh the list and try again.");
        }
        if(wired > 1)
        {
            return("Lian Li says to connect only the controller you update. Turn off the PC, unplug the USB cables of your other Lian Li controllers, then come back here.");
        }
    }

    QStringList names;
    for(const TrapShackConflicts::App& app : TrapShackConflicts::Running({ "Lian Li" }))
    {
        if((app.id == "lconnect" && route != "lconnect") || app.id == "signalrgb" || app.id == "openrgb")
        {
            names.append(app.name);
        }
    }
    if(!names.isEmpty())
    {
        return("Close " + names.join(" and ") + " first, also next to the clock. It could talk to the device during the update.");
    }
    if(window->ServiceInstalled() && !window->IsServiceMode())
    {
        return("The background service isn't answering, so TrapShack can't be sure it lets go of the device. Restart the PC and try again.");
    }
    return(QString());
}

QString TrapShackBridge::updateFirmware(const QString& id)
{
    /* What is connected now, not when the page opened */
    hubs = ReadHubs();
    Tell(&TrapShackBridge::firmwareChanged);

    const QVariantList list = Firmware();
    const auto         row  = std::find_if(list.begin(), list.end(), [&id](const QVariant& one) { return(!id.isEmpty() && one.toMap().value("update").toString() == id); });

    if(row == list.end())
    {
        return("That device isn't there any more. Refresh the list.");
    }

    const QVariantMap device   = row->toMap();
    const QString     route    = device.value("route").toString();
    const QString     obstacle = firmwareObstacle(route);
    if(!obstacle.isEmpty())
    {
        return(obstacle);
    }

    TrapShackDeviceUpdate::Session session;
    session.service = window->IsServiceMode();

    if(route == "tool")
    {
        session.hub       = *std::find_if(hubs.begin(), hubs.end(), [&id](const TrapShackFirmware::Hub& one) { return(one.path == id.toStdString()); });
    }
    else
    {
        session.route     = route == "armoury" ? TrapShackFirmware::ROUTE_ARMOURY : TrapShackFirmware::ROUTE_LCONNECT;
        session.hub.model = device.value("name").toString().toStdString();
        session.hub.path  = id.toStdString();

        for(const QVariant& cooler : window->Screens() ? window->Screens()->Coolers() : QVariantList())
        {
            if(cooler.toMap().value("key").toString() == id)
            {
                session.hub.version = cooler.toMap().value("firmware").toString().toStdString();
            }
        }
    }

    if(!TrapShackDeviceUpdate::Save(session))
    {
        return("TrapShack couldn't get ready for the update. Nothing was changed.");
    }

    window->RestartApplication("--device-update");
    return(QString());
}

void TrapShackBridge::refreshConflicts()            { conflicts_valid = false; Tell(&TrapShackBridge::conflictsChanged); }

void TrapShackBridge::ignoreConflict(const QString& id, bool ignored)
{
    TrapShackConflicts::SetIgnored(id, ignored);
    conflicts_valid = false;
    window->DevicesPage()->RefreshNotices();
    Tell(&TrapShackBridge::conflictsChanged);
    emit toast(ignored ? "Ignored. It won't be flagged again" : "Watching it again");
}

void TrapShackBridge::turnOffConflict(const QString& id)
{
    for(const QVariant& value : Conflicts())
    {
        QVariantMap app = value.toMap();
        if(app.value("id").toString() == id)
        {
            /* Its services (stopped, and set to manual unless from ASUS) and its programs (closed) */
            QStringList targets = app.value("services").toString().split(", ", Qt::SkipEmptyParts);
            for(const QString& program : app.value("programs").toString().split(",", Qt::SkipEmptyParts))
            {
                targets.append("proc:" + program);
            }

            TrapShackDiagnostics::TurnOffServices(targets, this, [this]()
            {
                conflicts_valid = false;
                Tell(&TrapShackBridge::conflictsChanged);
                window->DevicesPage()->RefreshNotices();
                window->RescanDevices();
            });
            emit toast("Closing " + app.value("name").toString() + ". Windows will ask for permission");
        }
    }
}

bool TrapShackBridge::DynamicLighting() const
{
#ifdef _WIN32
    QSettings lighting("HKEY_CURRENT_USER\\Software\\Microsoft\\Lighting", QSettings::NativeFormat);
    return(lighting.value("AmbientLightingEnabled", 0).toInt() != 0);
#else
    return(false);
#endif
}

void TrapShackBridge::showWelcome()                 { emit welcomeRequested(); }

void TrapShackBridge::copyText(const QString& text)
{
    QGuiApplication::clipboard()->setText(text);
    emit toast("Copied");
}

void TrapShackBridge::finishWelcome(bool service, const QString& fans)
{
    TrapShackTheme::Settings()->setValue("setup/done", true);
    TrapShackTheme::Settings()->sync();

    /* Only what is new: a preset sent again would put every fan back on it. What isn't known counts as new */
    const bool known = FansProblem().isEmpty();
    if(fans == "bios")
    {
        if(!known || FansEnabled()) setFansEnabled(false);
    }
    else if(!fans.isEmpty() && (!known || !FansEnabled() || fans != FanPreset()))
    {
        setFanPreset(fans);
    }
    emit settingsChanged();

    if(service && window->ServiceSupported() && !window->ServiceInstalled())
    {
        window->SetServiceEnabled(true);
    }
}

void TrapShackBridge::minimize()            { window->showMinimized(); }
void TrapShackBridge::toggleMaximize()      { window->ToggleMaximized(); }
void TrapShackBridge::closeWindow()         { window->close(); }

static QRectF RectFrom(const QVariant& value)
{
    QVariantList r = value.toList();
    return((r.size() == 4) ? QRectF(r[0].toReal(), r[1].toReal(), r[2].toReal(), r[3].toReal()) : QRectF());
}

void TrapShackBridge::setTitleBar(qreal height, const QVariantList& holes, const QVariantList& max_rect)
{
    QVector<QRectF> rects;
    for(const QVariant& hole : holes) rects.append(RectFrom(hole));
    window->SetTitleBarLayout(height, rects, RectFrom(max_rect));
}

QVariant TrapShackBridge::uiSetting(const QString& key, const QVariant& fallback) const
{
    /* The file holds everything as text, where "false" would count as true */
    QVariant value = TrapShackTheme::Settings()->value("ui/" + key, fallback);
    return(!fallback.isValid() || value.convert(fallback.metaType()) ? value : fallback);
}

void TrapShackBridge::setUiSetting(const QString& key, const QVariant& value)
{
    TrapShackTheme::Settings()->setValue("ui/" + key, value);
}

void TrapShackBridge::setSpeed(int value)               { window->LightingPage()->SetSpeed(value); }
void TrapShackBridge::setReverse(bool reverse)          { window->LightingPage()->SetReverse(reverse); }
void TrapShackBridge::power()                           { window->LightingPage()->Power(); }
void TrapShackBridge::openPage(const QString& page)     { window->ShowClassicPage(page); }
void TrapShackBridge::rescan()                          { rescan_toast = true; Tell(&TrapShackBridge::devicesChanged); window->RescanDevices(); }
void TrapShackBridge::identifyFan(const QString& id)    { window->FansPage()->IdentifyFromApp(id); }
void TrapShackBridge::healthRun()                       { window->HealthRun(false); }
void TrapShackBridge::healthRunSecond()                 { window->HealthRun(true); }
void TrapShackBridge::healthDismiss()                   { window->HealthDismiss(); }
void TrapShackBridge::showUpdate()                      { window->ShowUpdate(); }

bool TrapShackBridge::unseen() const
{
    return(!TrapShackSmokeTest::Enabled() && TrapShackCovered::Unseen(window));
}

void TrapShackBridge::openGamingView()                  { window->OpenGamingView(); }
void TrapShackBridge::readSensors(bool restart)         { window->FansPage()->ReadSensors(restart); }

/* Where nobody sees it, only the temperatures of the icon by the clock need it */
void TrapShackBridge::pollFans()
{
    if(unseen() && (!window->ShowsTrayIcon() || (polled.isValid() && polled.elapsed() < 30000)))
    {
        return;
    }
    polled.start();
    window->FansPage()->PollOnce();
}

/* Toasts call a preset what its button is called */
void TrapShackBridge::setFanPreset(const QString& key)
{
    static const QMap<QString, QString> SAID { { "quiet", "Silent fan preset on" }, { "balanced", "Balanced fan preset on" }, { "performance", "Performance fan preset on" },
                                               { "full", "Fans at full speed" }, { "custom", "Your own fan settings are on" } };

    window->FansPage()->SetPresetFromApp(key);
    if(SAID.contains(key))
    {
        emit toast(SAID[key]);
    }
}

void TrapShackBridge::openDevice(int index)
{
    window->OpenDeviceAt(index);
}

void TrapShackBridge::setPartOn(const QString& id, bool on)
{
    window->FansPage()->SendFanFromApp(id, QJsonObject { { "on", on } });
}

void TrapShackBridge::setPartPreset(const QString& id, const QString& preset)
{
    window->FansPage()->SendFanFromApp(id, QJsonObject { { "preset", preset } });
}

void TrapShackBridge::namePlug(const QString& id, const QString& role, const QString& cooler)
{
    window->FansPage()->SendFanFromApp(id, QJsonObject { { "role", role }, { "cooler", cooler } });
}

void TrapShackBridge::findQuiet(const QString& id, const QString& step)
{
    window->FansPage()->SendCommand(QJsonObject { { "cmd", "find_quiet" }, { "id", id }, { "do", step } });
}

void TrapShackBridge::setFansEnabled(bool on)
{
    QJsonObject command;
    command["cmd"]     = QString("set");
    command["enabled"] = on;
    window->FansPage()->SendCommand(command);
}

void TrapShackBridge::setFanSync(bool on)
{
    QJsonObject command;
    command["cmd"]      = QString("set");
    command["sync_rpm"] = on;
    window->FansPage()->SendCommand(command);
}

QVariantList TrapShackBridge::presetCurve(const QString& key, const QString& source) const
{
    QVariantList list;
    for(const QPointF& point : TrapShackFansPage::PresetCurve((key == "custom" || key == "full") ? QString("balanced") : key, source))
    {
        list.append(QVariantMap({ { "t", point.x() }, { "p", point.y() } }));
    }
    return(list);
}

static QJsonArray CurveJson(const QVariantList& points)
{
    QJsonArray array;
    for(const QVariant& point : points)
    {
        QVariantMap pair = point.toMap();
        if(pair.contains("t") && pair.contains("p")) array.append(QJsonArray({ qBound(0.0, pair.value("t").toDouble(), 110.0), qBound(0.0, pair.value("p").toDouble(), 100.0) }));
    }
    return(array);
}

void TrapShackBridge::setFanMode(const QString& id, const QString& mode)
{
    QJsonObject changes;
    changes["mode"] = mode;
    window->FansPage()->SendFanFromApp(id, changes);
}

void TrapShackBridge::setFanCurve(const QString& id, const QVariantList& curve, const QString& source)
{
    QJsonObject changes;
    changes["mode"]   = QString("curve");
    changes["curve"]  = CurveJson(curve);
    changes["source"] = source;
    window->FansPage()->SendFanFromApp(id, changes);
}

void TrapShackBridge::setFanFixed(const QString& id, int percent)
{
    QJsonObject changes;
    changes["mode"]  = QString("fixed");
    changes["fixed"] = qBound(0, percent, 100);
    window->FansPage()->SendFanFromApp(id, changes);
}

void TrapShackBridge::setFanFollow(const QString& id, const QString& source)
{
    QJsonObject changes;
    changes["source"] = source;
    window->FansPage()->SendFanFromApp(id, changes);
}

void TrapShackBridge::setClassicArea(qreal x, qreal y, qreal width, qreal height)
{
    window->SetClassicArea(QRectF(x, y, width, height));
}
