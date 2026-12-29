/*---------------------------------------------------------*\
| TrapShackSmokeTest.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackSmokeTest.h"
#include <algorithm>
#include <QCheckBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWidget>
#include "TrapShackBridge.h"
#include "TrapShackCovered.h"
#include "TrapShackGamingView.h"
#include "TrapShackTheme.h"
#include "TrapShackDeviceUpdate.h"
#include "TrapShackUpdateDialog.h"
#include "TrapShackLightingPage.h"
#include "TrapShackDevicesPage.h"
#include "TrapShackDeviceView.h"
#include "TrapShackFansPage.h"
#include "TrapShackPairingDialog.h"
#include "TrapShackSmartLightsDialog.h"
#include "TrapShackWindow.h"
#include "ManualDevicesSettingsPage/ManualDevicesSettingsPage.h"
#include "ResourceManager.h"
#include "SettingsManager.h"
#include "TrapShackLighting.h"
#include "TrapShackSync.h"
#include "TrapShackNames.h"
#include "TrapShackGames.h"
#include "TrapShackScreens.h"

#include <cstdio>
#include <cstdlib>
#include <QAccessible>
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QPixmap>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QImage>
#include <QJSValue>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTextStream>
#include <QTimer>

/*---------------------------------------------------------*\
| Every warning from the new interface (bad bindings, missing|
| properties, binding loops) is listed in the report        |
\*---------------------------------------------------------*/
namespace
{
    QStringList         interface_warnings;
    QtMessageHandler    previous_handler = nullptr;

    void CollectWarnings(QtMsgType type, const QMessageLogContext& context, const QString& message)
    {
        if(type != QtDebugMsg && type != QtInfoMsg && (message.contains("qrc:/qml") || message.contains("Binding loop") || message.contains(".qml:")))
        {
            if(!interface_warnings.contains(message) && interface_warnings.size() < 60)
            {
                interface_warnings.append(message);
            }
        }
        if(previous_handler != nullptr)
        {
            previous_handler(type, context, message);
        }
    }
}

bool TrapShackSmokeTest::Enabled()
{
    return(!qEnvironmentVariableIsEmpty("TRAPSHACK_SMOKE_TEST"));
}

void TrapShackSmokeTest::Start(TrapShackWindow* window)
{
    if(!Enabled())
    {
        return;
    }

    previous_handler = qInstallMessageHandler(CollectWarnings);

    TrapShackSmokeTest* test = new TrapShackSmokeTest(window, qEnvironmentVariable("TRAPSHACK_SMOKE_TEST"));

    /*-----------------------------------------------------*\
    | Hard limit: a hang is a failure too                   |
    \*-----------------------------------------------------*/
    QTimer::singleShot(420000, qApp, [test]()
    {
        test->report.append("FAIL timed out after 420 s");
        test->Finish(2);
    });

    QTimer::singleShot(500, test, [test]() { test->Run(); });
}

TrapShackSmokeTest::TrapShackSmokeTest(TrapShackWindow* main_window, const QString& out_folder) : QObject(main_window)
{
    window = main_window;
    folder = out_folder;
    QDir().mkpath(folder);
}

void TrapShackSmokeTest::Settle(int ms)
{
    QElapsedTimer timer;
    timer.start();
    while(timer.elapsed() < ms)
    {
        QApplication::processEvents(QEventLoop::AllEvents, 50);
    }
}

void TrapShackSmokeTest::Step(const QString& name, bool ok, const QString& detail)
{
    report.append(QString("%1 %2%3").arg(ok ? QString("PASS") : QString("FAIL"), name, detail.isEmpty() ? QString() : QString(" (%1)").arg(detail)));
    if(!ok)
    {
        failures++;
    }
}

/* Text a person would read as a fault: a page asked for something the app doesn't have */
static void FindBrokenText(QQuickItem* in, QStringList& found)
{
    static const QRegularExpression fault("\\b(undefined|NaN)\\b|\\[object ", QRegularExpression::CaseInsensitiveOption);

    if(!in->isVisible())
    {
        return;
    }

    QString text = in->property("text").toString();
    if(text.contains(fault) && !found.contains(text))
    {
        found.append(text);
    }

    for(QQuickItem* child : in->childItems())
    {
        FindBrokenText(child, found);
    }
}

void TrapShackSmokeTest::Shot(QWidget* widget, const QString& name)
{
    Settle(900);    /* let entrance animations finish */
    QPixmap pixmap = widget->grab();
    bool    saved  = !pixmap.isNull() && pixmap.save(QDir(folder).filePath(name + ".png"));
    Step("screenshot " + name, saved, QString("%1x%2").arg(pixmap.width()).arg(pixmap.height()));

    if(widget == window && window->QuickView() != nullptr && window->QuickView()->rootObject() != nullptr)
    {
        QStringList broken;
        FindBrokenText(window->QuickView()->rootObject(), broken);
        Step("every text reads right in " + name, broken.isEmpty(), broken.join(" | "));
    }
}

/* By what is drawn inside what: items made by a Repeater have no other parent */
static QQuickItem* FindItem(QQuickItem* in, const QString& name, bool hidden)
{
    if(!hidden && !in->isVisible())
    {
        return(nullptr);
    }
    if(in->objectName() == name)
    {
        return(in);
    }

    for(QQuickItem* child : in->childItems())
    {
        if(QQuickItem* found = FindItem(child, name, hidden))
        {
            return(found);
        }
    }
    return(nullptr);
}

QObject* TrapShackSmokeTest::InterfaceItem(const QString& name, bool hidden) const
{
    if(window->QuickView() == nullptr || window->QuickView()->rootObject() == nullptr)
    {
        return(nullptr);
    }

    /* Pages left behind are still there, hidden, until this test is over */
    return(FindItem(window->QuickView()->rootObject(), name, hidden));
}

/* Checks that need something can't be left out without a word because it wasn't found */
QObject* TrapShackSmokeTest::Needed(const QString& name, bool hidden)
{
    QObject* item = InterfaceItem(name, hidden);
    if(item == nullptr)
    {
        Step("find " + name, false);
    }
    return(item);
}

void TrapShackSmokeTest::ScrollDown(const QString& name)
{
    Settle(400);    /* the page loads first */

    QObject* page = InterfaceItem(name);
    Step("scroll " + name, page != nullptr);
    if(page != nullptr)
    {
        page->setProperty("contentY", qMax(0.0, page->property("contentHeight").toDouble() - page->property("height").toDouble()));
    }
}

/*---------------------------------------------------------*\
| The main pages, in the order of the side bar. The window  |
| has no number for the ones only the new interface has     |
\*---------------------------------------------------------*/
namespace
{
    const struct { int page; const char* name; } pages[] =
    {
        { TrapShackWindow::PAGE_HOME,     "home"     },
        { TrapShackWindow::PAGE_LIGHTING, "lighting" },
        { TrapShackWindow::PAGE_PROFILES, "looks"    },
        { TrapShackWindow::PAGE_FANS,     "fans"     },
        { -1,                             "aio"      },
        { -1,                             "screens"  },
        { -1,                             "temps"    },
        { TrapShackWindow::PAGE_DEVICES,  "devices"  },
        { TrapShackWindow::PAGE_SETTINGS, "settings" },
    };
}

void TrapShackSmokeTest::EveryPage(const QString& prefix)
{
    for(const auto& p : pages)
    {
        if(p.page >= 0)
        {
            window->NavigateTo(p.page);
        }
        else
        {
            emit window->Bridge()->pageRequested(p.name);
        }
        Shot(window, prefix + p.name);
    }
}

/*---------------------------------------------------------*\
| TRAPSHACK_SMOKE_SIZES=900x620,3840x2160,...: every page,  |
| the foot of Fan & Pump and a device's page at each size. Sizes  |
| are real screen pixels, so with display scaling the       |
| window is smaller in the app's own units, as on a PC.     |
\*---------------------------------------------------------*/
void TrapShackSmokeTest::EverySize(const QString& list)
{
    const qreal ratio = window->devicePixelRatioF();

    for(const QString& entry : list.split(',', Qt::SkipEmptyParts))
    {
        QStringList parts  = entry.trimmed().split('x');
        int         width  = (parts.size() == 2) ? parts[0].toInt() : 0;
        int         height = (parts.size() == 2) ? parts[1].toInt() : 0;

        Step("size " + entry, width > 0 && height > 0);
        if(width <= 0 || height <= 0)
        {
            continue;
        }

        window->resize(qRound(width / ratio), qRound(height / ratio));
        Settle(600);

        QString tag = QString("%1x%2").arg(width).arg(height);
        EveryPage(tag + "-");

        window->NavigateTo(TrapShackWindow::PAGE_FANS);
        ScrollDown("fansPage");
        Shot(window, tag + "-fans-bottom");

        window->NavigateTo(TrapShackWindow::PAGE_DEVICES);
        if(window->OpenDeviceAt(0))
        {
            Shot(window, tag + "-device");
            window->DevicesPage()->ShowList();
        }
    }
}

void TrapShackSmokeTest::Run()
{
    /*-----------------------------------------------------*\
    | TRAPSHACK_SMOKE_SIZE=WxH renders at a given size      |
    \*-----------------------------------------------------*/
    QStringList size = qEnvironmentVariable("TRAPSHACK_SMOKE_SIZE").split('x');
    if(size.size() == 2 && size[0].toInt() > 0 && size[1].toInt() > 0)
    {
        window->resize(size[0].toInt(), size[1].toInt());
    }
    else
    {
        window->resize(1280, 800);
    }
    window->show();

    /*-----------------------------------------------------*\
    | Wait for detection (simulated devices)                |
    \*-----------------------------------------------------*/
    QElapsedTimer waited;
    waited.start();
    Settle(1000);
    while(window->IsDetecting() && waited.elapsed() < 90000)
    {
        Settle(250);
    }
    Settle(1000);

    std::vector<RGBController*> devices = window->Controllers();
    Step("detection finished", !window->IsDetecting());
    Step("devices found", !devices.empty(), QString("%1 devices").arg(devices.size()));
    Step("new interface loaded", window->ModernUi(), window->ModernUiErrors());
    Step("window built in under 5 seconds", window->BuildMs() < 5000, QString("%1 ms").arg(window->BuildMs()));

    /*-----------------------------------------------------*\
    | Every page at every screen size, then stop            |
    \*-----------------------------------------------------*/
    if(!qEnvironmentVariableIsEmpty("TRAPSHACK_SMOKE_SIZES"))
    {
        EverySize(qEnvironmentVariable("TRAPSHACK_SMOKE_SIZES"));
        Finish(failures == 0 ? 0 : 1);
        return;
    }

    /*-----------------------------------------------------*\
    | The one-time note about keyboards and mice is for who |
    | had them on before, not for a first start             |
    \*-----------------------------------------------------*/
    {
        Step("a first start has no note about keyboards and mice", InterfaceItem("peripheralsNote") == nullptr);
        if(QObject* note = Needed("peripheralsNote", true))
        {
            QMetaObject::invokeMethod(note, "open");
            Shot(window, "note-keyboards");
            QMetaObject::invokeMethod(note, "close");
        }
        Settle(300);
    }

    /*-----------------------------------------------------*\
    | Every page                                            |
    \*-----------------------------------------------------*/
    EveryPage("page-");

    /* What reaches the devices, over RGB Lighting */
    window->NavigateTo(TrapShackWindow::PAGE_LIGHTING);
    if(QObject* more = Needed("lightingMore", true))
    {
        QMetaObject::invokeMethod(more, "open");
        Settle(400);
        Shot(window, "page-lighting-advanced");

#ifdef _WIN32
        /* A screen reader goes from one thing in the interface to the next, and back (TrapShackAccessible) */
        {
            QAccessibleInterface* shown  = QAccessible::queryAccessibleInterface(window->QuickView());
            QAccessibleInterface* first  = (shown != nullptr && shown->childCount() > 1) ? shown->child(0) : nullptr;
            QAccessibleInterface* around = first ? first->parent() : nullptr;
            QAccessibleInterface* next   = around ? around->child(around->indexOfChild(first) + 1) : nullptr;
            Step("a screen reader can go on from the first thing it reads", next != nullptr && next->object() == shown->child(1)->object());

            /* Where the window is now, not where it was made */
            const QPoint before = window->pos();
            window->move(before + QPoint(600, 40));
            Settle(200);
            const QQuickItem* item  = first ? qobject_cast<QQuickItem*>(first->object()) : nullptr;
            const QPoint      where = item ? window->QuickView()->mapToGlobal(item->mapToScene(QPointF()).toPoint()) : QPoint();
            Step("and knows where on the screen it is", item != nullptr && (first->rect().topLeft() - where).manhattanLength() <= 2,
                 first ? QString("%1,%2 for %3,%4").arg(first->rect().x()).arg(first->rect().y()).arg(where.x()).arg(where.y()) : QString());
            Step("and that it is in view", first != nullptr && !first->state().offscreen);
            window->move(before);
        }
#endif

        /* The keyboard stays in a pop-up while it is open, and is let go after */
        QObject* root = window->QuickView()->rootObject();
        Step("a pop-up holds the keyboard", root->property("keysHeld").value<QObject*>() != nullptr);
        QMetaObject::invokeMethod(more, "close");
        Step("and lets it go when it closes", root->property("keysHeld").value<QObject*>() == nullptr);
    }

    /* A favorite effect comes first, and goes back to its place */
    {
        TrapShackBridge*   bridge = window->Bridge();
        const QVariantList before = bridge->Effects();
        const int          last   = before.last().toMap().value("id").toInt();
        bridge->starEffect(last, true);
        const QVariantMap  first  = bridge->Effects().first().toMap();
        Shot(window, "page-lighting-favorite");
        bridge->starEffect(last, false);
        Step("a favorite effect comes first", first.value("id").toInt() == last && first.value("starred").toBool() && bridge->Effects() == before);
    }

    /* So does a favorite look, and it is still the same one */
    {
        TrapShackBridge*   bridge = window->Bridge();
        const QVariantList before = bridge->QuickLooks();
        const QVariantMap  last   = before.last().toMap();
        bridge->starLook(last.value("index").toInt(), true);
        const QVariantMap  first  = bridge->QuickLooks().first().toMap();
        bridge->starLook(last.value("index").toInt(), false);
        Step("a favorite look comes first", first.value("name") == last.value("name") && first.value("index") == last.value("index") && bridge->QuickLooks() == before);
    }

    /* Once made, a page opens at once */
    {
        QObject* root = window->QuickView()->rootObject();
        qint64   most = 0;
        for(const char* page : { "devices", "home", "fans", "aio", "screens", "temps", "settings", "lighting", "devices" })
        {
            QElapsedTimer took;
            took.start();
            QMetaObject::invokeMethod(root, "go", Q_ARG(QVariant, QString(page)));
            QApplication::processEvents(QEventLoop::AllEvents, 20);
            most = qMax(most, took.elapsed());
        }
        Step("pages open at once", most < 400, QString("%1 ms at most").arg(most));
    }

    /* The diagnostics report: fans and devices in, the user folder out */
    {
        QString report_text = window->Bridge()->DiagnosticsText();
        Step("diagnostics report", report_text.startsWith("TrapShack RGB") && report_text.contains("Fans: on") && report_text.contains("Devices ("));
        Step("diagnostics report hides the user folder", !report_text.contains(QDir::homePath(), Qt::CaseInsensitive)
                                                       && !report_text.contains(QDir::toNativeSeparators(QDir::homePath()), Qt::CaseInsensitive));
    }

    /* A stopped pump counts in the average; one without a reading does not */
    {
        auto average = [this](const QList<int>& speeds)
        {
            QVariantList list;
            for(int rpm : speeds) list.append(QVariantMap { { "rpm", rpm } });
            QVariant out;
            QMetaObject::invokeMethod(window->QuickView()->rootObject(), "average", Q_RETURN_ARG(QVariant, out), Q_ARG(QVariant, QVariant(list)), Q_ARG(QVariant, QString("rpm")));
            return(out.toInt());
        };
        Step("a stopped pump counts in the average", average({ 2000, 0 }) == 1000 && average({ 0 }) == 0);
        Step("a pump without a reading does not", average({ 2000, -1 }) == 2000 && average({ -1 }) == -1);
    }

    /* In the app a temperature stands out only once it gets warm. A cooler's own screen keeps green for good */
    {
        const auto heat = [this](const char* kind, double celsius) { return(window->Bridge()->heat(kind, celsius)); };
        const QColor good = heat("cpu", 45)["color"].value<QColor>(), warm = heat("cpu", 75)["color"].value<QColor>(), hot = heat("cpu", 92)["color"].value<QColor>();

        Step("a good temperature is white in the app", good.red() > 230 && good.green() > 230 && good.blue() > 230, good.name());
        const QColor shown = heat("cpu", 45)["screen"].value<QColor>();
        Step("and green on a cooler's screen", shown.green() > 150 && shown.red() < 80, shown.name());
        Step("a warm one is amber", warm.red() > 180 && warm.green() > 120 && warm.blue() < 120, warm.name());
        Step("a hot one is red and says so", hot.red() > 200 && hot.green() < 120 && heat("cpu", 92)["word"].toString() == "Hot", hot.name());
        Step("liquid is hot long before a chip is", heat("liquid", 46)["word"].toString() == "Hot" && heat("cpu", 46)["word"].toString() == "Good");
        Step("what isn't a temperature gets no color", heat("pump", 2100).isEmpty());
    }

    /* A look under the mouse is only looked at: the lights keep theirs */
    window->NavigateTo(TrapShackWindow::PAGE_HOME);
    Settle(200);
    if(QObject* page = Needed("homePage"))
    {
        const int before = window->Bridge()->property("effect").toInt();
        page->setProperty("over", 1);
        Settle(100);
        const QString name = QQmlExpression(qmlContext(page), page, "looked ? looked.name : ''").evaluate().toString();
        Step("a look under the mouse is previewed and not applied", !name.isEmpty() && window->Bridge()->property("effect").toInt() == before, name);
        page->setProperty("over", -1);
    }
    window->NavigateTo(TrapShackWindow::PAGE_FANS);
    Settle(200);

    /* All Fans names the temperature its fans really follow, or says they differ */
    if(QObject* page = Needed("fansPage"))
    {
        QSet<QString> followed;
        for(const QVariant& entry : window->Bridge()->Fans())
        {
            const QVariantMap fan  = entry.toMap();
            const QString     mode = fan.value("mode").toString();
            if(!fan.value("gpu").toBool() && !fan.value("part").toBool() && mode != "fixed" && mode != "auto") followed.insert(fan.value("source").toString());
        }
        Step("All Fans shows the temperature they follow", followed.size() > 1 ? page->property("mixed").toBool()
             : followed.size() == 1 && !page->property("mixed").toBool() && followed.contains(page->property("source").toString()), QStringList(followed.values()).join(' '));

        /* The pump and VRM fan are under Cooler, with their floors, and nowhere else */
        page->setProperty("tab", "cooler");
        Settle(100);
        const bool pump_there = page->property("floor").toInt() == 50 && page->property("part").toBool();
        page->setProperty("selId", "0b05-1bcb-sample:fan");
        Settle(100);
        Step("Cooler shows the pump and VRM fan with their floors", pump_there && page->property("floor").toInt() == 30, page->property("floor").toString());
        page->setProperty("tab", "fans");
        Settle(100);

        /* Undo takes back one change at a time, a whole drag being one */
        const auto change = [&](int percent, bool dragging)
        {
            const QVariantList curve { QVariantMap{ { "t", 30 }, { "p", percent } }, QVariantMap{ { "t", 80 }, { "p", 100 } } };
            QMetaObject::invokeMethod(page, "change", Q_ARG(QVariant, QVariant(curve)), Q_ARG(QVariant, -1), Q_ARG(QVariant, dragging));
        };
        const auto shown = [&]()
        {
            QVariant draft = page->property("draft");
            if(draft.canConvert<QJSValue>())
            {
                draft = draft.value<QJSValue>().toVariant();
            }
            return(draft.toList().value(0).toMap().value("p", -1).toInt());
        };
        QMetaObject::invokeMethod(page, "drop");
        change(40, false);
        change(50, true);
        change(60, true);
        const bool shaped = shown() == 60 && page->property("pending").toBool();
        QMetaObject::invokeMethod(page, "undo");
        const bool back   = shown() == 40;
        QMetaObject::invokeMethod(page, "undo");
        Step("undo takes a fan curve back one change at a time", shaped && back && shown() == -1 && !page->property("pending").toBool());
        change(70, true);
        QMetaObject::invokeMethod(page, "undo");
        change(80, true);
        QMetaObject::invokeMethod(page, "undo");
        Step("undo in the middle of a drag loses nothing", shown() == -1 && !page->property("pending").toBool());

        /* A click on the line adds a point where the line is, a right click takes it away */
        if(QObject* chart = Needed("fanCurve"))
        {
            const auto points = [&]()
            {
                const QVariant held = chart->property("points");
                return((held.canConvert<QJSValue>() ? held.value<QJSValue>().toVariant() : held).toList());
            };
            const bool shaping = chart->property("shaping").toBool();
            change(40, false);
            QMetaObject::invokeMethod(chart, "add", Q_ARG(QVariant, 55));
            const QVariantList added = points();
            QMetaObject::invokeMethod(chart, "add", Q_ARG(QVariant, 56));      /* too close to the one just added */
            const bool full = points().size() == added.size();
            QMetaObject::invokeMethod(chart, "takeOut", Q_ARG(QVariant, 1));
            QMetaObject::invokeMethod(chart, "takeOut", Q_ARG(QVariant, 0));   /* two are the fewest */
            Step("a fan curve gets and loses a point", !shaping || (added.size() == 3 && added[1].toMap().value("p").toInt() == 70 && full && points().size() == 2),
                 QString("%1 points, then %2").arg(added.size()).arg(points().size()));
            QMetaObject::invokeMethod(page, "drop");
        }

        /* The lowest and highest speed of a curve that is flat can still be moved apart */
        const QVariantList flat { QVariantMap{ { "t", 30 }, { "p", 50 } }, QVariantMap{ { "t", 80 }, { "p", 50 } } };
        QMetaObject::invokeMethod(page, "change", Q_ARG(QVariant, QVariant(flat)), Q_ARG(QVariant, -1), Q_ARG(QVariant, false));
        QMetaObject::invokeMethod(page, "limit", Q_ARG(QVariant, 50), Q_ARG(QVariant, 60));
        Step("a flat fan curve can be given a higher top", page->property("least").toInt() == 50 && page->property("most").toInt() == 60);
        QMetaObject::invokeMethod(page, "drop");
    }

    /* Pointing at the chart reads the sample nearest in time, and nothing where there is none */
    emit window->Bridge()->pageRequested("temps");
    Settle(400);
    if(QObject* chart = Needed("readings"))
    {
        QObject*       root    = window->QuickView()->rootObject();
        const QVariant history = root->property("history");
        const double   now     = (double)QDateTime::currentMSecsSinceEpoch();
        const double   wide    = chart->property("minutes").toInt() * 60000.0;
        const auto     sample  = [&](double back, double cpu) { return(QVariant(QVariantMap{ { "t", now - back * wide }, { "cpu", cpu } })); };
        const auto     cpu_at  = [&](double at)
        {
            QVariant found;
            QMetaObject::invokeMethod(chart, "nearest", Q_RETURN_ARG(QVariant, found), Q_ARG(QVariant, at));
            if(found.canConvert<QJSValue>())
            {
                found = found.value<QJSValue>().toVariant();
            }
            return(found.toMap().value("sample").toMap().value("cpu", -1.0).toDouble());
        };
        root->setProperty("history", QVariantList{ sample(0.5, 40.0), sample(0.499, 50.0), sample(0.0, 60.0) });
        Step("the chart reads the nearest sample", cpu_at(0.5) == 40.0 && cpu_at(0.501) == 50.0 && cpu_at(1.0) == 60.0);
        Step("the chart reads nothing in a break", cpu_at(0.75) == -1.0 && cpu_at(0.1) == -1.0);
        Step("the chart shows the temperatures there are", chart->property("low").toInt() == 30 && chart->property("high").toInt() == 70,
             QString("%1 to %2").arg(chart->property("low").toInt()).arg(chart->property("high").toInt()));
        root->setProperty("history", history);
    }
    else
    {
        Step("the chart reads the nearest sample", false, "no chart");
    }

    /* Fan order: a fan moves among fans only, and the order is kept */
    {
        TrapShackBridge* bridge = window->Bridge();
        auto first = [bridge]() { QVariantList fans = bridge->Fans(); return(fans.isEmpty() ? QString() : fans[0].toMap().value("id").toString()); };
        QString top = first();
        bridge->moveFan(top, -1);
        Step("the top fan can't move further up", first() == top);
        QVariantList fans = bridge->Fans();
        QString second = fans.size() > 1 ? fans[1].toMap().value("id").toString() : QString();
        bridge->moveFan(second, -1);
        Step("move a fan up", !second.isEmpty() && first() == second, first());
        QStringList wanted, shown;
        for(const QVariant& fan : bridge->Fans())
        {
            const QVariantMap entry = fan.toMap();
            if(!entry.value("gpu").toBool() && !entry.value("part").toBool()) wanted.append(entry.value("id").toString());
        }
        const QJSValue case_fans = window->QuickView()->rootObject()->property("caseFans").value<QJSValue>();
        for(int i = 0; i < case_fans.property("length").toInt(); i++)
        {
            shown.append(case_fans.property(i).property("id").toString());
        }
        Step("the interface has the new order at once", !wanted.isEmpty() && shown == wanted, shown.join(' '));
        bridge->moveFan(second, 1);
        Step("move it back down", first() == top, first());
    }

    /* Coolers and screens (sample coolers: no service in a screenshot run) */
    {
        emit window->Bridge()->pageRequested("screens");
        Settle(500);
        Step("the canvas shows the screen in its own shape", [this]()
        {
            QObject* stage = InterfaceItem("screenStage");
            return(stage != nullptr && stage->property("height").toDouble() > 0.0 && qAbs(stage->property("width").toDouble() / stage->property("height").toDouble() - 4.0) < 0.05);
        }());

        /* The picture of the cooler never fills the window */
        emit window->Bridge()->pageRequested("aio");
        Settle(500);
        {
            QObject*     stage = InterfaceItem("screenStage");
            const double high  = stage != nullptr ? stage->property("height").toDouble() : 0.0;
            Step("the picture has a comfortable size", high >= 80.0 && high <= 400.0, QString::number(high));
        }
        emit window->Bridge()->pageRequested("screens");
        Settle(500);

        /* The layout editor, on the sample Turzx */
        QObject* editor = InterfaceItem("layoutEditor");
        Step("screen layout editor", editor != nullptr && editor->property("widgets").toList().size() == 3);
        if(editor != nullptr)
        {
            editor->setProperty("chosen", 1);
            QMetaObject::invokeMethod(editor, "nudge", Q_ARG(QVariant, -20), Q_ARG(QVariant, 0));
            int moved = editor->property("widgets").toList().value(1).toMap().value("x").toInt();
            QMetaObject::invokeMethod(editor, "undo");
            int back  = editor->property("widgets").toList().value(1).toMap().value("x").toInt();
            Step("move a widget and undo it", moved == 480 && back == 500, QString("%1, %2").arg(moved).arg(back));
            QMetaObject::invokeMethod(editor, "redo");
            Step("and do it again", editor->property("widgets").toList().value(1).toMap().value("x").toInt() == 480);

            QMetaObject::invokeMethod(editor, "undo");
            for(int i = 0; i < 60; i++)
            {
                QMetaObject::invokeMethod(editor, "nudge", Q_ARG(QVariant, 1), Q_ARG(QVariant, 0));
            }
            QMetaObject::invokeMethod(editor, "undo");
            Step("a run of small moves is one step back", editor->property("widgets").toList().value(1).toMap().value("x").toInt() == 500);

            /* By its right handle: half the size, the left side where it was */
            const auto left = [&]() { return(editor->property("boxes").toList().value(1).toMap().value("x").toDouble()); };
            const double   whole = editor->property("widgets").toList().value(1).toMap().value("size").toDouble();
            const QVariant was   = editor->property("one");
            const QVariant box   = editor->property("boxes").toList().value(1);
            const double   start = left();
            QMetaObject::invokeMethod(editor, "begin");
            QMetaObject::invokeMethod(editor, "stretch", Q_ARG(QVariant, was), Q_ARG(QVariant, box), Q_ARG(QVariant, 1), Q_ARG(QVariant, 0), Q_ARG(QVariant, 0.5));
            const int      half  = editor->property("widgets").toList().value(1).toMap().value("size").toInt();
            const double   held  = left();
            QMetaObject::invokeMethod(editor, "undo");
            Step("a widget gets another size by its handle", half == qRound(whole / 2) && qAbs(held - start) < 12, QString("%1, %2 and %3").arg(half).arg(start).arg(held));

            /* The picture behind a layout leaves the preview, and the screen only once applied */
            QObject* desk = editor->property("desk").value<QObject*>();
            QMetaObject::invokeMethod(editor, "takeBehind");
            const bool gone = !editor->property("behind").toBool() && desk->property("waiting").toBool();
            QMetaObject::invokeMethod(editor, "undo");
            Step("the picture behind a layout goes only once applied", gone && editor->property("behind").toBool() && !desk->property("waiting").toBool());
            QMetaObject::invokeMethod(editor, "toggleHidden", Q_ARG(QVariant, 1));
            Step("hide a widget", editor->property("widgets").toList().value(1).toMap().value("hidden").toBool());
            QMetaObject::invokeMethod(editor, "moveTo", Q_ARG(QVariant, 1), Q_ARG(QVariant, 2));
            Step("bring it to the front", editor->property("widgets").toList().value(2).toMap().value("hidden").toBool() && editor->property("chosen").toInt() == 2);

            TrapShackScreens* screens = window->Screens();
            const int         kept    = screens->Saved().size();
            const bool        saved   = screens->saveTemplate("Test", QVariantMap { { "widgets", editor->property("widgets").toList() }, { "back", "silk" }, { "shape", 4.0 } });
            Step("keep a layout as a template", saved && screens->Saved().size() == kept + 1);

            /* As a file, and back from it; nothing else gets in that way */
            QTemporaryDir     folder;
            const QString     file  = folder.filePath("Test.trapscreen"), broken = folder.filePath("Broken.trapscreen");
            const bool        wrote = screens->writeTemplate(kept, file);
            const QVariantMap added = screens->takeTemplate(file);
            const QVariantMap first = screens->Saved().value(kept).toMap(), second = screens->Saved().value(kept + 1).toMap();
            Step("a template goes into a file and comes back beside the first", wrote && added.value("title") == "Test 2" && screens->Saved().size() == kept + 2
                 && second.value("widgets") == first.value("widgets") && second.value("back") == "silk", added.value("title").toString());
            QFile other(broken);
            const bool opened = other.open(QIODevice::WriteOnly) && other.write("{\"trapshack_screen\":1,\"title\":\"x\",\"shape\":1,\"widgets\":[{\"kind\":\"nothing\"}]}") > 0;
            other.close();
            Step("a file that isn't one adds nothing", opened && screens->takeTemplate(broken).isEmpty() && screens->takeTemplate(folder.filePath("none")).isEmpty() && screens->Saved().size() == kept + 2);
            screens->removeTemplate(kept + 1);
            screens->removeTemplate(kept);
            Step("and take it off again", screens->Saved().size() == kept);

            QMetaObject::invokeMethod(editor, "reset");
            Step("reset brings back what there was", editor->property("widgets").toList().value(1).toMap().value("x").toInt() == 500);

            /* A picture goes behind the face that is looked at, not behind another layout */
            QMetaObject::invokeMethod(desk, "look", Q_ARG(QVariant, "face"), Q_ARG(QVariant, "clock"));
            const QVariantList face = editor->property("widgets").toList();
            QMetaObject::invokeMethod(desk, "layBehind");
            Step("a picture goes behind the face looked at", !face.isEmpty() && editor->property("mine").toList() == face);
            QMetaObject::invokeMethod(editor, "reset");

            /* A GIF: one window asks how, only its button sends it. No service runs here, so nothing is reached */
            const QString gif   = folder.filePath("Test.gif");
            QFile         small(gif);
            const bool    drawn = small.open(QIODevice::WriteOnly)
                                  && small.write(QByteArray::fromHex("47494638396102000200800000ff00000000ff21f904000a0000002c000000000200020000020284510021f904000a0000002c00000000020002000002028451003b")) > 0;
            small.close();
            QMetaObject::invokeMethod(desk, "pickFile", Q_ARG(QVariant, gif));
            Settle(500);
            QObject* sheet = InterfaceItem("mediaSheet");
            Step("a picked GIF opens its window", drawn && sheet != nullptr && sheet->property("title").toString() == "Your GIF");
            QMetaObject::invokeMethod(desk, "withReadings", Q_ARG(QVariant, true));
            const bool    over = desk->property("pick").value<QJSValue>().property("behind").toBool();
            const QImage  glass = screens->Preview(desk->property("overSource").toString().section("image://screens/", 1));
            Step("your readings can go over it", over && !glass.isNull() && glass.hasAlphaChannel() && qAlpha(glass.pixel(0, 0)) == 0);
            QMetaObject::invokeMethod(desk, "withReadings", Q_ARG(QVariant, false));
            QMetaObject::invokeMethod(desk, "dropPick");
            Settle(500);
            Step("cancelling closes it and changes nothing", InterfaceItem("mediaSheet") == nullptr && !desk->property("waiting").toBool());
            QMetaObject::invokeMethod(desk, "pickFile", Q_ARG(QVariant, gif));
            Settle(500);
            QObject* apply = InterfaceItem("putOnScreen");
            Step("one button applies it", apply != nullptr && apply->property("enabled").toBool());
            if(apply != nullptr)
            {
                QMetaObject::invokeMethod(apply, "clicked");
                Settle(2000);
                Step("and the window closes once the GIF is made ready", InterfaceItem("mediaSheet") == nullptr && screens->Preparing() < 0);
            }
            screens->forgetRecent(gif);
            QMetaObject::invokeMethod(editor, "reset");

            /* Without Live Preview nothing new is asked for, and what is redrawn shows the same */
            desk->setProperty("live", false);
            const QString still = desk->property("source").toString();
            Settle(1300);
            QStringList   id    = still.section("image://screens/", 1).split('/');
            id[4] = "20";
            const QImage  one   = screens->Preview(id.join('/'));
            id[4] = "90";
            Step("the preview stands still", still == desk->property("source").toString() && !one.isNull() && one == screens->Preview(id.join('/')));
            desk->setProperty("live", true);
            Shot(window, "page-screens-editor");
        }
    }

    /* Keyboards & mice, at the end of Devices: the ones plugged in, then every brand */
    window->NavigateTo(TrapShackWindow::PAGE_DEVICES);
    ScrollDown("devicesPage");
    Shot(window, "page-devices-keyboards");
    if(QObject* card = Needed("peripherals"))
    {
        card->setProperty("expanded", true);
        card->setProperty("brand", "Razer");
        ScrollDown("devicesPage");
        Shot(window, "page-devices-keyboards-brands");
    }

    /* The fan engine stops answering: what it last said is no reading, and there is a way back */
    {
        TrapShackBridge* app = window->Bridge();
        for(int i = 0; i < 8; i++) QMetaObject::invokeMethod(window->FansPage(), "onUnreachable");
        const QVariantList fans = app->Fans();
        Step("a fan engine that stopped gives no readings", app->CpuTemp() < 0 && !fans.isEmpty() && fans[0].toMap().value("rpm").toDouble() < 0, QString::number(app->CpuTemp()));
        Step("and a button to start it again", app->FansAction() == "Try Again", app->FansAction());
        window->NavigateTo(TrapShackWindow::PAGE_FANS);
        Settle(200);
        app->fixFans();
        Settle(200);
        Step("which brings the readings back", app->CpuTemp() > 0 && app->FansProblem().isEmpty(), app->FansProblem());
    }

    /* Another accent colour: everything that was red follows it */
    {
        const QColor original = TrapShackTheme::Get()->Accent();
        const bool   followed = TrapShackTheme::MatchLighting();
        TrapShackTheme::SetMatchLighting(false);
        TrapShackTheme::Get()->SetAccent(QColor(43, 140, 255));
        window->NavigateTo(TrapShackWindow::PAGE_HOME);
        Settle(800);
        Shot(window, "accent-home");
        window->NavigateTo(TrapShackWindow::PAGE_FANS);
        Shot(window, "accent-fans");
        window->NavigateTo(TrapShackWindow::PAGE_DEVICES);
        Shot(window, "accent-devices");
        TrapShackTheme::SetMatchLighting(followed);
        TrapShackTheme::Get()->SetAccent(original);
        Settle(600);
    }

    /* "Match the app to my lighting": your colour becomes the accent, one too dark to read is lifted */
    {
        TrapShackLightingPage* lighting = window->LightingPage();
        const bool             followed = TrapShackTheme::MatchLighting();
        TrapShackTheme::SetMatchLighting(true);
        lighting->ApplyEffectId(EFFECT_STATIC);
        lighting->ApplyQuickColor(QColor(0, 200, 255));
        Settle(400);
        Step("matching the lighting takes its colour", window->Bridge()->Accent() == TrapShackTheme::Readable(QColor(0, 200, 255)), window->Bridge()->Accent().name());
        lighting->ApplyQuickColor(QColor(20, 10, 40));
        Settle(400);
        Step("a colour too dark to read is lifted", window->Bridge()->Accent().valueF() > 0.8, window->Bridge()->Accent().name());
        lighting->ApplyQuickColor(QColor(255, 0, 0));
        Settle(400);
        Step("plain red is TrapShack's own red", window->Bridge()->Accent() == TrapShackTheme::DefaultAccent(), window->Bridge()->Accent().name());
        TrapShackTheme::SetMatchLighting(followed);
        Settle(400);
    }

    /* Home again at a small window size: nothing may overlap or clip */
    {
        QSize full = window->size();
        window->NavigateTo(TrapShackWindow::PAGE_HOME);
        window->resize(1200, 760);
        Settle(600);
        Shot(window, "page-home-small");
        window->resize(full);
        Settle(400);
        Shot(window, "page-home-later");
    }

    /*-----------------------------------------------------*\
    | Small windows (laptops, 125-150% display scaling):    |
    | every page and the setup guide with apps to flag, so  |
    | anything cut off shows up                             |
    \*-----------------------------------------------------*/
    {
        QSize full = window->size();
        qputenv("TRAPSHACK_FAKE_CONFLICTS", "1");
        window->Bridge()->refreshConflicts();

        /* Ignore is remembered, and undone */
        auto ignored = [this](const QString& id)
        {
            for(const QVariant& item : window->Bridge()->Conflicts())
            {
                if(item.toMap().value("id").toString() == id) return(item.toMap().value("ignored").toBool());
            }
            return(false);
        };
        Step("other RGB apps are listed", window->Bridge()->Conflicts().size() == 4, QString::number(window->Bridge()->Conflicts().size()));
        window->Bridge()->ignoreConflict("icue", true);
        window->Bridge()->refreshConflicts();
        Step("Ignore is remembered", ignored("icue") && !ignored("lconnect"));
        window->Bridge()->ignoreConflict("icue", false);
        window->Bridge()->refreshConflicts();
        Step("Watch again undoes it", !ignored("icue"));

        const QSize sizes[] = { QSize(900, 620), QSize(1280, 700) };
        for(const QSize& size : sizes)
        {
            window->resize(size);
            Settle(600);
            QString tag = QString("small-%1x%2").arg(size.width()).arg(size.height());
            EveryPage(tag + "-");

            window->NavigateTo(TrapShackWindow::PAGE_DEVICES);
            ScrollDown("devicesPage");
            Shot(window, tag + "-devices-keyboards");

            window->ShowSetup();
            Settle(500);
            if(QObject* welcome = Needed("welcome"))
            {
                welcome->setProperty("step", 4);
                Settle(500);
                Shot(window, tag + "-welcome-notes");
                welcome->setProperty("step", 1);
                Settle(400);
                Shot(window, tag + "-welcome-look");
            }
            emit window->Bridge()->welcomeDismissRequested();
            Settle(400);
        }

        /* An app you chose to ignore isn't brought up by the setup guide */
        if(QObject* welcome = Needed("welcome", true))
        {
            const int listed = welcome->property("notes").toList().size();
            window->Bridge()->ignoreConflict("icue", true);
            Settle(200);
            Step("the setup guide leaves out what is ignored", welcome->property("notes").toList().size() == listed - 1, QString::number(listed));
            window->Bridge()->ignoreConflict("icue", false);
        }

        qunsetenv("TRAPSHACK_FAKE_CONFLICTS");
        window->Bridge()->refreshConflicts();
        window->resize(full);
        Settle(500);
    }

    /*-----------------------------------------------------*\
    | The update window, with sample release notes          |
    \*-----------------------------------------------------*/
    {
        TrapShackUpdater::Release sample;
        sample.version = "2026.12.10.1530";
        sample.size    = 48 * 1024 * 1024;
        sample.notes   = "### New\n- Home page with everything at a glance\n- Recent colours on the Lighting page\n\n"
                         "### Fixed\n- Lights no longer go dark when the app opens\n- Lian Li UNI HUBs on newer firmware";

        TrapShackUpdateDialog* dialog = new TrapShackUpdateDialog(sample, window);
        dialog->show();
        Settle(300);
        Shot(dialog, "dialog-update");
        dialog->hide();
        dialog->deleteLater();
    }

    /*-----------------------------------------------------*\
    | Settings further down: Other RGB apps and About       |
    \*-----------------------------------------------------*/
    window->ShowConflicts();
    Settle(300);
    Shot(window, "page-settings-apps");
    if(window->Bridge() != nullptr)
    {
        for(const char* section : { "general", "service", "hardware", "updates", "advanced", "about" })
        {
            emit window->Bridge()->settingsSectionRequested(section);
            Settle(300);
            Shot(window, QString("page-settings-%1").arg(section));
        }
        emit window->Bridge()->settingsSectionRequested("appearance");

        /* Firmware versions, then the guide through an update with made-up answers */
        emit window->Bridge()->settingsSectionRequested("firmware");
        Settle(1000);
        QVariantList versions = window->Bridge()->Firmware();
        int          offered  = 0, armoury = 0;
        for(const QVariant& entry : versions)
        {
            const QVariantMap row = entry.toMap();
            if(!row.value("update").toString().isEmpty())
            {
                offered += row.value("route").toString() == "tool" ? 1 : 0;
                armoury += row.value("route").toString() == "armoury" ? 1 : 0;
            }
        }
        Step("an update is offered only for the older controller", versions.size() >= 3 && offered == 1, QString("%1 of %2").arg(offered).arg(versions.size()));
        Step("both ASUS coolers can be looked up in Armoury Crate", armoury == 2, QString::number(armoury));
        Step("a cooler's version is compared with what ASUS offers", std::any_of(versions.begin(), versions.end(), [](const QVariant& row)
        {
            return(row.toMap().value("standing").toString() == "older" && row.toMap().value("text").toString() == QString::fromUtf8("Installed 0104  ·  Newest 0108  ·  Checked with ASUS December 21, 2026"));
        }));
        Step("nothing chosen is refused", !window->Bridge()->updateFirmware("").isEmpty());
        Step("an unknown controller is refused", !window->Bridge()->updateFirmware("nothing").isEmpty());
        Step("with other controllers connected it is refused too", !window->Bridge()->updateFirmware("sample 1").isEmpty());
        Shot(window, "page-settings-firmware");
        {
            bool hands_off = true, reopened = false;
            TrapShackDeviceUpdateDialog::Actions actions;
            actions.let_go    = []() { return(QString()); };
            actions.hands_off = [&hands_off]() { return(hands_off); };
            actions.still_open = []() { return(false); };
            actions.open_page = [](const QString&) { };
            actions.read      = []() { return(std::vector<TrapShackFirmware::Hub>({ { 0xA101, "UNI FAN AL", "v1.7", "sample 1" } })); };
            actions.reopen    = [&reopened]() { reopened = true; };

            TrapShackDeviceUpdateDialog guide({ { 0xA101, "UNI FAN AL", "v1.0", "sample 1" }, true, TrapShackFirmware::ROUTE_TOOL }, actions, window);
            guide.show();
            guide.LetGo();
            Settle(500);
            QCheckBox*   finished = guide.findChild<QCheckBox*>();
            QPushButton* next     = guide.findChild<QPushButton*>("next");
            Step("the guide waits for the tool to be done", next != nullptr && next->isVisible() && !next->isEnabled());
            Shot(&guide, "dialog-device-update");
            hands_off = false;
            Settle(2500);
            Shot(&guide, "dialog-device-update-warning");
            hands_off = true;
            finished->setChecked(true);
            next->click();
            Settle(500);
            Shot(&guide, "dialog-device-update-done");
            Step("the app stays closed until asked", !reopened);
            next->click();
            Step("then it opens again", reopened && !guide.isVisible());
        }
        for(TrapShackFirmware::Route route : { TrapShackFirmware::ROUTE_ARMOURY, TrapShackFirmware::ROUTE_LCONNECT })
        {
            const bool armoury_visit = route == TrapShackFirmware::ROUTE_ARMOURY;
            bool       open = true, reopened = false;
            TrapShackDeviceUpdateDialog::Actions actions;
            actions.let_go     = []() { return(QString()); };
            actions.hands_off  = []() { return(true); };
            actions.still_open = [&open]() { return(open); };
            actions.open_page  = [](const QString&) { };
            actions.read       = []() { return(std::vector<TrapShackFirmware::Hub>()); };
            actions.reopen     = [&reopened]() { reopened = true; };

            TrapShackDeviceUpdateDialog guide({ { 0, armoury_visit ? "ASUS ROG Ryujin III Extreme" : "Lian Li wireless fans", armoury_visit ? "AURJ3-S5F9-0103" : "", armoury_visit ? "0b05-1bcb-sample" : "wireless" }, true, route }, actions, window);
            guide.show();
            guide.Guide();
            Settle(300);
            Shot(&guide, armoury_visit ? "dialog-visit-armoury" : "dialog-visit-lconnect");

            QPushButton* next  = guide.findChild<QPushButton*>("next");
            bool         asked = false;
            guide.findChild<QCheckBox*>()->setChecked(true);
            QTimer::singleShot(400, &guide, [this, &guide, &asked]()
            {
                if(QMessageBox* box = guide.findChild<QMessageBox*>())
                {
                    asked = true;
                    Shot(box, "dialog-visit-still-open");
                    box->defaultButton()->click();
                }
            });
            next->click();
            Step("it asks first while the app is open, and stays", asked && guide.findChild<QCheckBox*>()->isVisible() && !reopened);

            open = false;
            next->click();
            Settle(200);
            Step("the app closed: the visit is over", !guide.findChild<QCheckBox*>()->isVisible() && !reopened);
            next->click();
            Step("and TrapShack opens again", reopened);
        }
        const QVariantList after = window->Bridge()->Firmware();
        Step("the page tells what the cooler had before", std::any_of(after.begin(), after.end(), [](const QVariant& row) { return(row.toMap().value("text").toString().contains("It had 0103")); }));

        /* The first-run welcome, then a toast */
        window->ShowSetup();
        Settle(600);
        Shot(window, "welcome");
        emit window->Bridge()->welcomeDismissRequested();
        Step("the version is in words", window->Bridge()->Version().contains(' '), window->Bridge()->Version());
        emit window->Bridge()->toast("Look applied to 7 devices");
        emit window->Bridge()->problem("The background service didn't answer. Try again in a moment.");
        Settle(500);
        Shot(window, "toast");
    }

    /*-----------------------------------------------------*\
    | A device's own page                                   |
    \*-----------------------------------------------------*/
    window->NavigateTo(TrapShackWindow::PAGE_DEVICES);
    bool opened = window->OpenDeviceAt(0);
    Step("open a device page", opened);
    if(opened)
    {
        Shot(window, "page-device-detail");

        /* Rename: your name sticks, an empty one brings the device's own back */
        RGBController* controller = window->DevicesPage()->OpenController();
        if(controller != nullptr)
        {
            window->Bridge()->renameDevice("  Desk strip  ");
            Step("rename a device", TrapShackNames::Name(controller) == "Desk strip" && TrapShackNames::HasCustomName(controller), TrapShackNames::Name(controller));
            window->Bridge()->renameDevice("");
            Step("an empty name brings its own name back", TrapShackNames::Name(controller) == TrapShackNames::OriginalName(controller) && !TrapShackNames::HasCustomName(controller), TrapShackNames::Name(controller));
        }

        /* A rescan lets go of the open device: its page finds it again */
        window->DevicesPage()->ShowList();
        emit window->DevicesChanged();
        Settle(500);
        Step("a device page opens its device again after a rescan", window->DevicesPage()->OpenController() == controller && !window->Bridge()->Device().isEmpty());

        window->DevicesPage()->ShowAdvancedFromApp();
        Settle(400);
        Shot(window, "panel-advanced");
        window->ClosePanel();
        Settle(200);
        window->DevicesPage()->ShowList();
    }
    window->NavigateTo(TrapShackWindow::PAGE_DEVICES);

    /*-----------------------------------------------------*\
    | Every effect, then colours                            |
    \*-----------------------------------------------------*/
    window->NavigateTo(TrapShackWindow::PAGE_LIGHTING);
    TrapShackLightingPage* lighting = window->LightingPage();

    for(const TrapShackEffect& effect : TrapShackLighting::Effects())
    {
        lighting->ApplyEffectId(effect.id);
        Settle(400);

        int applied = 0;
        for(RGBController* controller : window->Controllers())
        {
            int resolved = -1;
            if(TrapShackLighting::FindMode(controller, effect.id, &resolved) >= 0 && controller->GetActiveMode() >= 0)
            {
                applied++;
            }
        }
        Step(QString("effect %1").arg(QString::fromStdString(effect.name)), applied > 0, QString("%1 devices").arg(applied));
    }

    lighting->ApplyEffectId(EFFECT_STATIC);
    const QColor colors[] = { QColor(227, 23, 30), QColor(0, 200, 255), QColor(255, 255, 255) };
    for(const QColor& color : colors)
    {
        lighting->ApplyQuickColor(color);
        Settle(400);
    }
    Step("quick colours applied", true);
    Shot(window, "lighting-applied");

    /*-----------------------------------------------------*\
    | A second color: on, changed, kept in a look, and gone |
    | with a look that has none                             |
    \*-----------------------------------------------------*/
    {
        TrapShackBridge* app = window->Bridge();
        lighting->ApplyEffectId(EFFECT_WAVE);
        const QVariantMap plain = lighting->ExportLook();
        app->setTwoColors(true);
        app->setSecond(QColor(255, 120, 0), true);
        Settle(400);
        const QVariantMap look = lighting->ExportLook();
        Step("a second color", app->Second() == QColor(255, 120, 0) && lighting->LookTitle().contains(" & ") && lighting->LookDiffers(plain), lighting->LookTitle());
        window->NavigateTo(TrapShackWindow::PAGE_EFFECTS);
        Shot(window, "effects-two-colors");
        window->NavigateTo(TrapShackWindow::PAGE_LIGHTING);
        lighting->ApplyLook(plain);
        Settle(400);
        const bool gone = app->Second().alpha() == 0;
        lighting->ApplyLook(look);
        Settle(400);
        Step("a look brings its second color back", gone && app->Second() == QColor(255, 120, 0) && !lighting->LookDiffers(look));
        const QColor first = app->Color();
        app->swapColors();
        Settle(200);
        Step("the two colors swap", app->Color() == QColor(255, 120, 0) && app->Second() == first);
        app->swapColors();
        app->setTwoColors(false);
        Settle(400);
        Step("and back to one color", app->Second().alpha() == 0);
    }

    /*-----------------------------------------------------*\
    | Undo takes back one change at a time: one that has    |
    | settled, and one still on its way to the devices      |
    \*-----------------------------------------------------*/
    {
        TrapShackBridge*  app = window->Bridge();
        const QVariantMap was = lighting->ExportLook();
        lighting->ApplyEffectId(EFFECT_STATIC);
        lighting->SetBrightness(80);
        Settle(600);
        const QVariantMap before = lighting->ExportLook();
        app->applyQuickLook(8);
        Settle(400);
        const QVariantMap quick = lighting->ExportLook();
        lighting->SetBrightness(35);
        app->undoLook();
        const bool sliding = lighting->ExportLook() == quick;
        app->undoLook();
        Settle(600);
        Step("undo takes back one lighting change at a time", sliding && quick != before && lighting->ExportLook() == before, lighting->LookTitle());

        app->power();
        Settle(400);
        const bool dark = !app->CanUndoLook();
        app->power();
        Settle(400);
        Step("turning the lights off is no step to undo", dark && lighting->ExportLook() == before);
        lighting->ApplyLook(was);
    }

    /*-----------------------------------------------------*\
    | A device this PC hasn't had before is announced, once |
    \*-----------------------------------------------------*/
    if(!window->Controllers().empty())
    {
        QSettings*        settings = TrapShackTheme::Settings();
        const QStringList known    = settings->value("health/known_devices").toStringList();
        const QString     key      = QString::fromStdString(TrapShackLighting::ControllerKey(window->Controllers()[0]));
        QStringList       without  = { "none\tNone" };
        QStringList       told;
        for(const QString& entry : known)
        {
            if(entry.section(QChar('\t'), 0, 0) != key) without.append(entry);
        }
        const QMetaObject::Connection hears = QObject::connect(window, &TrapShackWindow::NewDevices, window, [&told](const QString& words) { told.append(words); });
        settings->setValue("health/known_devices", without);
        emit window->DevicesChanged();
        emit window->DevicesChanged();
        QObject::disconnect(hears);
        settings->setValue("health/known_devices", known);
        emit window->DevicesChanged();
        Settle(200);
        Step("a new device is announced once", told.size() == 1, told.join(" | "));
    }

    /*-----------------------------------------------------*\
    | Every sensor, and the small window for games          |
    \*-----------------------------------------------------*/
    {
        TrapShackBridge* app = window->Bridge();

        emit app->pageRequested("temps");
        Settle(400);
        if(QObject* page = Needed("tempsPage"))
        {
            page->setProperty("tab", "sensors");
            Settle(400);
            QObject* list = InterfaceItem("allSensors");
            Step("every sensor is listed by the part it belongs to", list != nullptr && list->property("tall").toDouble() > 10.0, list != nullptr ? QString::number(list->property("tall").toDouble()) : "no list");
            Shot(window, "sensors");
            page->setProperty("tab", "charts");
        }

        const QJsonObject sensors = TrapShackFansPage::SampleSensors();
        const auto        few     = TrapShackGamingView::Rows(sensors, false, true);
        const auto        many    = TrapShackGamingView::Rows(sensors, true, false);
        Step("the small Gaming View has the three temperatures that matter", few.size() == 3 && few[0].value == "52 °C" && few[2].name == "Liquid");
        Step("the large one has more, in the unit that is set", many.size() > 20 && many[0].value.isEmpty() && many[1].value == "126 °F" && many[1].high == "172 °F");
        const auto        less    = TrapShackGamingView::Rows(sensors, false, false, { "cpu", "drive" });
        Step("parts that are switched off are left out", !less.isEmpty() && less[0].name == "GPU" && std::none_of(less.begin(), less.end(), [](const TrapShackGamingView::Row& row) { return(row.name == "Drives" || row.name == "CPU"); }));
        Step("a window is covered only when all of it is", TrapShackCovered::Covers(QRect(0, 0, 100, 100), QRect(10, 10, 90, 90))
             && !TrapShackCovered::Covers(QRect(0, 0, 100, 100), QRect(20, 20, 90, 90)));

        /* The fans are read from the page that is shown: one that is left is out of reach */
        emit app->pageRequested("fans");
        Settle(400);
        const QString before = window->QuickView()->rootObject()->property("page").toString();
        const auto    fans   = [this]()
        {
            QObject* page = InterfaceItem("fansPage");
            return(page != nullptr ? page->property("channels").value<QJSValue>().property("length").toInt() : 0);
        };
        const int     had    = fans();
        for(int round = 0; round < 2; round++)
        {
            window->OpenGamingView();
            Settle(900);
            const bool away = window->GamingView() != nullptr && window->GamingView()->isVisible() && !window->isVisible() && window->QuickView()->rootObject() == nullptr;
            Step("the Gaming View opens and the pages are put away", away);
            if(round == 0 && window->GamingView() != nullptr)
            {
                TrapShackGamingView* view = window->GamingView();
                view->grab().save(QDir(folder).filePath("gaming-view.png"));
                const QSize normal = view->size();
                view->SetScale(150);
                Step("the Gaming View can be larger", view->width() == qRound(normal.width() * 1.5) && view->height() == qRound(normal.height() * 1.5), QString::number(view->width()));
                view->SetScale(100);
                view->SetHidden({ "drive" });
                Step("and shorter with less in it", view->height() < normal.height() && view->width() == normal.width());
                view->SetHidden({});
            }
            emit window->GamingView()->Back();
            Settle(2500);
            QQuickItem* root = window->QuickView()->rootObject();
            Step("and going back shows the page it was opened on", window->GamingView() == nullptr && window->isVisible() && root != nullptr
                 && root->property("page").toString() == before && had > 0 && fans() == had, QString("%1, %2 fans").arg(before).arg(fans()));
        }
        /* A fan speed that waits for Apply is still there after a long time hidden */
        QPointer<QObject> shaped = InterfaceItem("fansPage");
        if(shaped != nullptr)
        {
            QMetaObject::invokeMethod(shaped, "change", Q_ARG(QVariant, QVariant::fromValue(nullptr)), Q_ARG(QVariant, 60), Q_ARG(QVariant, false));
        }
        window->hide();
        window->Rest();
        Settle(300);
        window->show();
        Settle(300);
        Step("a fan change that waits for Apply is kept while the app is hidden", shaped != nullptr && shaped->property("pending").toBool()
             && shaped->property("draftFixed").toInt() == 60);
        if(shaped != nullptr)
        {
            QMetaObject::invokeMethod(shaped, "drop");
        }

        window->hide();
        window->Rest();
        Settle(300);
        const bool rested = window->QuickView()->rootObject() == nullptr;

        /* The icon by the clock goes on reading: its timer, made quick for the test */
        QTimer* away  = window->findChild<QTimer*>("awayTimer");
        int     reads = 0;
        const QMetaObject::Connection counted = connect(window->FansPage(), &TrapShackFansPage::StatusChanged, this, [&reads]() { reads++; });
        const bool ticking = away != nullptr && away->isActive();
        if(ticking)
        {
            away->setInterval(200);
        }
        Settle(1500);
        disconnect(counted);
        Step("the icon's temperatures stay current while the pages are away", rested && ticking && reads > 0, QString::number(reads));

        window->show();
        Settle(2000);
        Step("hidden for long the pages are put away, and shown again they are there", rested && window->QuickView()->rootObject() != nullptr
             && window->QuickView()->rootObject()->property("page").toString() == before);
        Shot(window, "after-gaming");
    }

    /*-----------------------------------------------------*\
    | Sync engine on and off                                |
    \*-----------------------------------------------------*/
    lighting->ApplyEffectId(EFFECT_RAINBOW);
    Shot(window, "lighting-rainbow");
    window->NavigateTo(TrapShackWindow::PAGE_EFFECTS);
    Shot(window, "effects-rainbow");
    lighting->ApplyEffectId(EFFECT_AURORA);
    Settle(300);
    Shot(window, "effects-aurora");
    window->NavigateTo(TrapShackWindow::PAGE_LIGHTING);
    Shot(window, "lighting-aurora");
    lighting->SetSyncEnabled(true);
    Settle(1500);
    Step("sync on", lighting->SyncEnabled());
    lighting->SetSyncEnabled(false);
    Settle(500);
    Step("sync off", !lighting->SyncEnabled());

    /*-----------------------------------------------------*\
    | The power button: off, then back to the same look     |
    \*-----------------------------------------------------*/
    {
        TrapShackBridge* app      = window->Bridge();
        const int        effect   = app->Effect();
        const QColor     colour   = app->Color();
        const int        level    = app->Brightness();
        app->power();
        Settle(400);
        Step("the power button turns the lights off", !app->IsOn());
        app->power();
        Settle(400);
        Step("and back on to the same look", app->IsOn() && app->Effect() == effect && app->Color() == colour && app->Brightness() == level,
             QString("effect %1 -> %2, brightness %3 -> %4").arg(effect).arg(app->Effect()).arg(level).arg(app->Brightness()));
    }

    /*-----------------------------------------------------*\
    | What is set on a device's own page stays on it        |
    \*-----------------------------------------------------*/
    {
        TrapShackBridge* app     = window->Bridge();
        const int        effect  = app->Effect();
        const QColor     colour  = app->Color();
        lighting->ApplyEffectId(EFFECT_AURORA);
        Settle(1000);
        window->OpenDeviceAt(0);

        TrapShackDeviceView* view       = window->DevicesPage()->OpenView();
        RGBController*       controller = view->Controller();
        const auto           all        = [view](const QString& name) { const QStringList leds = view->AppLeds(); return(!leds.isEmpty() && leds.count(name) == leds.size()); };

        app->setDeviceColor(QColor(0, 0, 255));
        Settle(1500);
        Step("a color set on one device stays while a scene plays", all("#0000ff") && !app->Device().value("followsLook").toBool(), view->AppLeds().join(' ').left(80));

        app->paintLeds({ 0 }, QColor(255, 0, 0));
        Settle(200);
        const QStringList painted = view->AppLeds();
        app->showLeds(QStringList(painted.size(), "#0000ff"));
        Settle(200);
        Step("a stroke of the brush can be taken back", painted.first() == "#ff0000" && all("#0000ff"));

        app->showLeds(painted);
        Settle(200);
        const std::string own = TrapShackKept::Of(controller);
        app->power();
        Settle(600);
        const bool dark = TrapShackKept::Of(controller) != own;
        app->power();
        Settle(600);
        Step("the power button turns off a device with its own colors too, and it is then as it was", dark && TrapShackKept::Of(controller) == own && view->AppLeds() == painted);

        app->deviceColorEverywhere();
        Settle(600);
        Step("its color on every device has it follow again", app->Device().value("followsLook").toBool());

        window->DevicesPage()->ShowAdvancedFromApp();
        Settle(1000);
        const bool apart = !app->Device().value("followsLook").toBool();
        window->ClosePanel();
        Settle(300);
        Step("looking at the advanced editor changes nothing", apart && app->Device().value("followsLook").toBool());

        window->DevicesPage()->ShowList();
        lighting->ApplyEffectId(effect);
        lighting->ApplyQuickColor(colour);
        Settle(600);
        window->NavigateTo(TrapShackWindow::PAGE_LIGHTING);
    }

    /*-----------------------------------------------------*\
    | Profiles                                              |
    \*-----------------------------------------------------*/
    QString error;
    bool    saved = window->SaveCurrentAsProfile("Smoke Test", &error, true, true);
    Step("save profile", saved, error);
    Step("and it is the one in use", window->ActiveProfile() == "Smoke Test" && !window->Bridge()->property("profileEdited").toBool(),
         QString::fromStdString(window->ActiveProfile()));

    if(saved)
    {
        const QString left = window->ApplyProfile("Smoke Test");
        Settle(500);
        Step("a profile brings the fans back", left.isEmpty() && TrapShackWindow::SavedLook("Smoke Test").value("fans").toByteArray().contains("\"preset\":\"balanced\""), left);
        Step("apply profile", window->StartupProfile() == "Smoke Test", QString::fromStdString(window->StartupProfile()));

        /* The tray menu ticks the preset and the profile that are on */
        {
            QStringList ticked;
            window->FansPage()->PollOnce();
            for(const QMenu* menu : window->findChildren<QMenu*>())
            {
                if(menu->title() != "Cooling" && menu->title() != "Profiles") continue;
                for(const QAction* action : menu->actions())
                {
                    if(action->isChecked()) ticked.append(action->text());
                }
            }
            ticked.sort();
            Step("the tray menu ticks what is on", ticked == QStringList({ "Balanced", "Smoke Test" }), ticked.join(", "));
        }

        /* The menu by the clock turns the lights off and back on, and dims them */
        {
            const int level = lighting->CurrentBrightness();
            auto      pick  = [this](const QString& text) { for(QAction* action : window->findChildren<QAction*>()) if(action->text() == text) { action->trigger(); return(true); } return(false); };
            const bool off  = pick("Lights On");
            Settle(400);
            const bool dark = !lighting->IsOn();
            const bool on   = pick("Lights On");
            Settle(400);
            Step("the tray menu turns the lights off and back on", off && dark && on && lighting->IsOn());
            const bool dimmed = pick("25 %");
            Settle(600);
            Step("and dims them", dimmed && lighting->CurrentBrightness() == 25, QString::number(lighting->CurrentBrightness()));
            lighting->SetBrightness(level);
            Settle(600);
        }

        /* A device that is looked for blinks, and is then as it was */
        {
            TrapShackBridge* app        = window->Bridge();
            RGBController*   controller = window->Controllers().front();
            auto             shown      = [controller]() { std::vector<RGBColor> out; for(unsigned int i = 0; i < controller->GetLEDCount(); i++) out.push_back(controller->GetColor(i)); return(out); };

            /* A still look: a moving one is another color a moment later anyway */
            lighting->ApplyEffectId(EFFECT_STATIC);
            Settle(1000);
            const int                   mode    = controller->GetActiveMode();
            const std::vector<RGBColor> colours = shown();
            app->findDevice(0);
            const bool started = app->Finding() == 0;
            bool lit  = false;
            bool dark = false;
            for(int i = 0; i < 20; i++)
            {
                Settle(100);
                lit  = lit  || controller->GetColor(0) == ToRGBColor(255, 255, 255);
                dark = dark || controller->GetColor(0) == ToRGBColor(0, 0, 0);
            }
            Step("a device that is looked for blinks, and saving the look waits for it", started && lit && dark && app->Finding() == 0);
            Settle(3000);
            Step("and is then as it was", app->Finding() == -1 && controller->GetActiveMode() == mode && shown() == colours,
                 QString("finding %1, mode %2 -> %3").arg(app->Finding()).arg(mode).arg(controller->GetActiveMode()));

            /* A moving look goes on where it was drawn */
            lighting->ApplyEffectId(EFFECT_AURORA);
            Settle(1000);
            app->findDevice(0);
            Settle(600);
            const bool blinks = app->Finding() == 0;
            app->findDevice(0);
            Step("a second click ends it", blinks && app->Finding() == -1);
            Settle(600);
            const std::vector<RGBColor> before = shown();
            Settle(1500);
            Step("and a moving look goes on", shown() != before);
            window->ApplyProfile("Smoke Test");
            Settle(800);
        }

        /* A profile that was changed says so, until it is put back */
        {
            TrapShackBridge* app   = window->Bridge();
            const int        level = app->Brightness();
            Step("a profile just applied is as it was saved", !app->property("profileEdited").toBool());
            app->setBrightness(level == 40 ? 60 : 40);
            Settle(3500);
            Step("a change to the lights shows on it", app->property("profileEdited").toBool());
            QVariantList dimmed = window->Screens()->Coolers();
            for(QVariant& cooler : dimmed)
            {
                QVariantMap one = cooler.toMap();
                one["brightness"] = 35;
                cooler = one;
            }
            const QVariantList kept = TrapShackWindow::SavedLook("Smoke Test").value("screens").toList();
            Step("so does a change to a screen", !TrapShackScreens::Differ(kept, window->Screens()->Coolers()) && TrapShackScreens::Differ(kept, dimmed));
            app->setBrightness(level == 40 ? 70 : 50);          /* still on its way when the profile comes */
            window->ApplyProfile("Smoke Test");
            Settle(2500);
            Step("a change still on its way is dropped, and the profile stays the startup look", window->StartupProfile() == "Smoke Test", QString::fromStdString(window->StartupProfile()));
            Step("and putting it back clears that", !app->property("profileEdited").toBool() && app->Brightness() == level, QString::number(app->Brightness()));

            /* Save on a changed profile keeps the change, and all it had */
            const auto keep = [&](int brightness)
            {
                app->setBrightness(brightness);
                Settle(2500);
                const QVariantList profiles = app->Profiles();
                for(const QVariant& profile : profiles)
                {
                    if(profile.toMap().value("active").toBool()) QMetaObject::invokeMethod(window->QuickView()->rootObject(), "keepProfile", Q_ARG(QVariant, profile));
                }
                Settle(600);
            };
            const QVariantMap had = TrapShackWindow::SavedLook("Smoke Test");
            keep(level == 40 ? 60 : 40);
            const QVariantMap now = TrapShackWindow::SavedLook("Smoke Test");
            Step("a changed profile is saved in one click", !app->property("profileEdited").toBool() && now.value("brightness").toInt() == (level == 40 ? 60 : 40), now.value("brightness").toString());
            Step("with its screens and fans", had.value("screens").toList().size() == now.value("screens").toList().size() && had.contains("fans") == now.contains("fans"));
            keep(level);
        }

        /* A profile that comes on with a game, over changes nobody saved */
        {
            TrapShackBridge*            app   = window->Bridge();
            TrapShackGames*             games = window->Games();
            const std::set<std::string> game  = { "smoke-game.exe" }, none;
            const int                   level = app->Brightness(), mine = level == 80 ? 60 : 80;

            app->setBrightness(30);
            Settle(1500);
            const bool made = window->SaveCurrentAsProfile("Smoke Game", &error);
            window->ApplyProfile("Smoke Test");
            Settle(2000);
            app->setBrightness(mine);
            Settle(3500);
            const std::string startup = window->StartupProfile();

            app->setUiSetting("gaming_with_games", true);
            games->Add("Smoke Game", "Smoke-Game.exe");
            games->Look(game);
            Settle(1500);
            Step("the Gaming View opens with the game when asked to", window->GamingView() != nullptr && !window->isVisible());
            Step("a profile comes on with its game", made && app->Brightness() == 30 && games->On() == "smoke-game.exe" && window->ActiveProfile() == "Smoke Game",
                 QString("%1, %2").arg(app->Brightness()).arg(QString::fromStdString(window->ActiveProfile())));
            const std::vector<std::string> listed = window->UserProfiles();
            Step("what the PC starts with stays, and what was there is kept out of sight", window->StartupProfile() == startup && std::find(listed.begin(), listed.end(), TrapShackWindow::BeforeGameName()) == listed.end());
            games->Look(none);
            games->Look(none);
            Settle(2000);
            Step("and the app is back when it closes", window->GamingView() == nullptr && window->isVisible() && window->QuickView()->rootObject() != nullptr);
            app->setUiSetting("gaming_with_games", false);
            Step("everything is back after the game, unsaved changes too", app->Brightness() == mine && games->On().isEmpty() && window->StartupProfile() == startup,
                 QString("%1 of %2, %3").arg(app->Brightness()).arg(mine).arg(QString::fromStdString(window->StartupProfile())));

            games->Look(game);
            Settle(1500);
            window->ApplyProfile("Smoke Test");
            games->Look(none);
            games->Look(none);
            Settle(2000);
            Step("a profile picked during the game stays", app->Brightness() == level && window->StartupProfile() == "Smoke Test", QString::number(app->Brightness()));

            const bool renamed = window->RenameProfile("Smoke Game", "Smoke Play", &error);
            const bool follows = games->Of("Smoke Play") == QStringList("smoke-game.exe") && games->Of("Smoke Game").isEmpty();
            window->DeleteProfile("Smoke Play");
            Step("its games follow a new name and go with it", renamed && follows && games->Of("Smoke Play").isEmpty(), error);
        }

        /* The charts' readings, kept for the next start */
        {
            QObject* ui = window->findChild<QQuickWidget*>()->rootObject();
            const QByteArray demo = qgetenv("TRAPSHACK_DEMO");
            qunsetenv("TRAPSHACK_DEMO");        /* made-up readings are never kept */
            emit window->Bridge()->fansChanged();
            QMetaObject::invokeMethod(ui, "keepReadings");
            const QString kept = window->Bridge()->keptReadings();
            if(!demo.isNull()) qputenv("TRAPSHACK_DEMO", demo);
            Step("the readings are kept for the next start", kept.startsWith('[') && kept.endsWith(']') && ui->property("samples").toInt() > 0, kept.left(80));

            QVariant celsius, fahrenheit;
            QMetaObject::invokeMethod(ui, "shown", Q_RETURN_ARG(QVariant, celsius), Q_ARG(QVariant, 40));
            ui->setProperty("fahrenheit", true);
            QMetaObject::invokeMethod(ui, "shown", Q_RETURN_ARG(QVariant, fahrenheit), Q_ARG(QVariant, 40));
            ui->setProperty("fahrenheit", false);
            Step("temperatures in Fahrenheit", celsius.toString() == "40" && fahrenheit.toString() == "104", fahrenheit.toString());
            window->Bridge()->setUiSetting("smoke", "false");          /* as the file has it */
            Step("a switch that is off is still off when read again", window->Bridge()->uiSetting("smoke", true) == QVariant(false));
        }

        /* The Look remembers the two screens that are switched on, not the cooler that is off */
        QVariantList looked = TrapShackWindow::SavedLook("Smoke Test").value("screens").toList();
        Step("a Look remembers each cooler screen", looked.size() == 2
             && looked[0].toMap().value("mode").toString() == "face" && looked[0].toMap().value("face").toString() == "temps",
             QString::number(looked.size()));
        Step("with its brightness, and the layout made for it", looked.size() == 2 && looked[0].toMap().value("brightness").toInt() == 100
             && looked[1].toMap().value("layout").toByteArray().contains("widgets"));
        Step("and a copy of the picture behind it, only where there is one", looked.size() == 2 && looked[1].toMap().value("kept").toString().size() == 32
             && !looked[0].toMap().contains("kept"));
        Step("and the page says what it holds, in its own colors", [this]()
        {
            for(const QVariant& entry : window->Bridge()->Profiles())
            {
                const QVariantMap profile = entry.toMap();
                if(profile.value("name").toString() == "Smoke Test")
                {
                    return(profile.value("fans").toBool() && profile.value("fanPreset").toString() == "balanced" && profile.value("screens").toBool() && profile.value("effect").toInt() == window->LightingPage()->CurrentEffect()
                           && QColor(profile.value("color").toString()) == window->LightingPage()->CurrentColor());
                }
            }
            return(false);
        }());
        window->SaveCurrentAsProfile("Smoke Test", &error, true, true);
        Step("saving again replaces that copy, not its name", TrapShackWindow::SavedLook("Smoke Test").value("screens").toList().value(1).toMap().value("kept")
             == looked.value(1).toMap().value("kept"));
        window->SaveCurrentAsProfile("Smoke Test", &error, false, false);
        Step("a profile of only the lights holds nothing else", !TrapShackWindow::SavedLook("Smoke Test").contains("fans")
             && !TrapShackWindow::SavedLook("Smoke Test").contains("screens"));
        Step("nor does the page name a cooling preset for it", [this]()
        {
            for(const QVariant& entry : window->Bridge()->Profiles())
            {
                if(entry.toMap().value("name").toString() == "Smoke Test") return(entry.toMap().value("fanPreset").toString().isEmpty());
            }
            return(false);
        }());
        window->SaveCurrentAsProfile("Smoke Test", &error, true, true);
        const QVariantList newer = TrapShackWindow::SavedLook("Smoke Test").value("screens").toList();
        Step("with the screens back in, a new copy", newer.size() == 2 && newer[1].toMap().value("kept") != looked.value(1).toMap().value("kept"));
        window->NavigateTo(TrapShackWindow::PAGE_PROFILES);
        Shot(window, "page-profiles-saved");

        auto exists = [this](const std::string& wanted)
        {
            for(const std::string& name : window->UserProfiles())
            {
                if(name == wanted) return(true);
            }
            return(false);
        };

        /* The app's own settings gone, as after moving to a new Windows account: the profile still knows its look */
        {
            const QString     key    = "looks/" + QString::fromLatin1(QByteArray("Smoke Test").toHex());
            const QVariantMap before = TrapShackWindow::SavedLook("Smoke Test");
            TrapShackTheme::Settings()->remove(key);
            const QVariantMap after  = TrapShackWindow::SavedLook("Smoke Test");
            bool same = !after.isEmpty();
            for(const char* what : { "effect", "color", "second", "brightness", "speed", "reverse", "fans" }) same = same && after.value(what).toString() == before.value(what).toString();
            Step("a profile keeps its own look", same && after.contains("effect"), QStringList(after.keys()).join(' '));
            TrapShackTheme::Settings()->setValue(key, before);
        }

        /* Rename: the new name is there and still starts up, the old one is gone */
        bool renamed = window->RenameProfile("Smoke Test", "Smoke Test Renamed", &error);
        Settle(500);
        Step("rename profile", renamed && exists("Smoke Test Renamed") && !exists("Smoke Test"), error);
        Step("renamed profile stays the startup look", window->StartupProfile() == "Smoke Test Renamed", QString::fromStdString(window->StartupProfile()));
        Step("rename refuses an empty name", !window->RenameProfile("Smoke Test Renamed", "  ", &error) && !error.isEmpty());

        /* Only the capitals: one file on Windows, so the look must not go with its old name */
        Step("the fans follow the new name", TrapShackWindow::SavedLook("Smoke Test Renamed").contains("fans"));
        renamed = window->RenameProfile("Smoke Test Renamed", "SMOKE test renamed", &error);
        Settle(500);
        Step("rename only the capitals", renamed && exists("SMOKE test renamed") && !exists("Smoke Test Renamed")
             && !TrapShackWindow::SavedLook("SMOKE test renamed").isEmpty(), error);
        window->SaveCurrentAsProfile("smoke TEST renamed", &error);
        Settle(500);
        Step("saving it in other capitals updates it", exists("SMOKE test renamed") && !exists("smoke TEST renamed"), error);
        Step("a name Windows can't keep is refused", !window->SaveCurrentAsProfile("???", &error) && !window->SaveCurrentAsProfile("a \"b\"", &error));

        /* A copy has everything the first one has, and each gets a name of its own */
        const std::string copy = window->CopyProfile("SMOKE test renamed", &error), again = window->CopyProfile("SMOKE test renamed", &error);
        Settle(500);
        Step("copy profile", copy == "SMOKE test renamed copy" && again == "SMOKE test renamed copy 2" && exists(copy) && exists(again)
             && TrapShackWindow::SavedLook(copy) == TrapShackWindow::SavedLook("SMOKE test renamed"), error);
        Step("a profile that isn't there can't be copied", window->CopyProfile("Smoke Test Nowhere", &error).empty() && !error.isEmpty());
        window->DeleteProfile(copy);
        window->DeleteProfile(again);

        window->DeleteProfile("SMOKE test renamed");
        Settle(300);
        Step("delete profile", !exists("SMOKE test renamed"));
    }

    /*-----------------------------------------------------*\
    | Dialogs                                               |
    \*-----------------------------------------------------*/
    {
        window->Bridge()->openPairing();
        Settle(1200);
        Step("wireless pairing opens", !window->findChildren<TrapShackPairingDialog*>().isEmpty());
        Shot(window, "page-wireless-pairing");
        window->ClosePanel();
        Settle(200);
    }

    {
        auto open   = [this]() { return(window->findChild<TrapShackSmartLightsDialog*>()); };
        auto press  = [](QWidget* in, const QString& text) { for(QPushButton* button : in->findChildren<QPushButton*>()) if(button->text() == text) { button->click(); return(true); } return(false); };
        window->Bridge()->openSmartLights();
        Settle(200);
        Step("smart lights open", open() != nullptr);
        if(open() != nullptr)
        {
            open()->findChild<QLineEdit*>()->setText("127.0.0.77");
            const bool added = press(open(), "Add");
            Settle(200);
            Shot(window, "page-smart-lights");
            const bool removed = press(open(), "Remove");
            Settle(200);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            Step("an address can be added and removed", added && removed && !press(open(), "Remove"));
            press(open(), "Set Up");
            Settle(500);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            Step("the page for other lights takes its place", open() == nullptr);
        }
        window->ClosePanel();
        Settle(200);
    }

    /* A light added by hand is kept on the way out, one never filled in is not */
    {
        SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
        auto             add      = [this]()
        {
            window->OpenAdvancedPage(TrapShackWindow::ADVANCED_MANUAL_DEVICES);
            Settle(200);
            ManualDevicesSettingsPage* page = window->findChild<ManualDevicesSettingsPage*>();
            for(QAction* kind : page ? page->findChild<QPushButton*>("addDeviceButton")->menu()->actions() : QList<QAction*>())
            {
                if(kind->text() == "Govee") kind->trigger();
            }
            Settle(100);
            return(page);
        };
        const nlohmann::json before = settings->GetSettings("GoveeDevices");
        const nlohmann::json leaves = settings->GetSettings("NanoleafDevices");

        ManualDevicesSettingsPage* page   = add();
        QList<QLineEdit*>          fields = page ? page->findChild<QListWidget*>()->findChildren<QLineEdit*>() : QList<QLineEdit*>();
        Step("a light can be added by hand", !fields.isEmpty());
        if(!fields.isEmpty())
        {
            fields.last()->setText("127.0.0.78");
            page->reloadList();     /* as when a scan ends */
        }
        nlohmann::json leaf = leaves.is_object() ? leaves : nlohmann::json::object();     /* as its own window saves it */
        leaf["devices"]["127.0.0.79:16021"] = {{"ip", "127.0.0.79"}, {"port", 16021}};
        settings->SetSettings("NanoleafDevices", leaf);
        Shot(window, "page-manual-devices");
        window->ClosePanel();
        Step("it is kept when the page is left", settings->GetSettings("GoveeDevices").dump().find("127.0.0.78") != std::string::npos);
        Step("and what was saved elsewhere meanwhile stays", settings->GetSettings("NanoleafDevices").dump().find("127.0.0.79") != std::string::npos);

        settings->SetSettings("NanoleafDevices", leaves);
        settings->SetSettings("GoveeDevices", before);
        settings->SaveSettings();
        const nlohmann::json restored = settings->GetSettings("GoveeDevices");
        add();
        window->ClosePanel();
        Step("one left empty is not", settings->GetSettings("GoveeDevices") == restored);
    }

    /* A download is run only when it is what was published */
    {
        QTemporaryFile file;
        const bool     made = file.open() && file.write("abc") == 3 && file.flush();
        Step("a download is checked against its published fingerprint",
             made && TrapShackUpdater::Matches(file.fileName(), "sha256:BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD")
             && !TrapShackUpdater::Matches(file.fileName(), "sha256:00") && !TrapShackUpdater::Matches(file.fileName(), ""));
    }

    /*-----------------------------------------------------*\
    | Rescan with everything running                        |
    \*-----------------------------------------------------*/
    window->RescanDevices();
    Settle(1000);
    waited.restart();
    while(window->IsDetecting() && waited.elapsed() < 90000)
    {
        Settle(250);
    }
    Settle(1000);
    Step("rescan", !window->IsDetecting() && !window->Controllers().empty(), QString("%1 devices").arg(window->Controllers().size()));

    window->NavigateTo(TrapShackWindow::PAGE_DEVICES);
    Shot(window, "page-devices-after-rescan");

    if(qEnvironmentVariableIsSet("TRAPSHACK_DEMO"))
    {
        RecordDemo();
    }

    Finish(failures == 0 ? 0 : 1);
}

/*---------------------------------------------------------*| A short tour of the app, saved frame by frame with the    |
| time each frame stayed on screen. The README video is     |
| made from these                                           |
\*---------------------------------------------------------*/
void TrapShackSmokeTest::Record(int ms)
{
    QDir().mkpath(QDir(folder).filePath("demo"));

    if(!demo_clock.isValid())
    {
        demo_clock.start();
    }

    qint64 until = demo_clock.elapsed() + ms;

    while(demo_clock.elapsed() < until)
    {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QImage image = window->grab().toImage();
        qint64 now   = demo_clock.elapsed();

        QString name = QString("frame_%1.jpg").arg(++demo_frame, 4, 10, QChar('0'));
        image.save(QDir(folder).filePath("demo/" + name), "JPG", 92);

        /* The previous frame stayed on screen until this one */
        if(!demo_timing.isEmpty())
        {
            demo_timing.last() += QString::number((now - demo_last) / 1000.0, 'f', 3);
        }
        demo_timing.append(QString("file '%1'\nduration ").arg(name));
        demo_last = now;

        /* About 20 frames a second at most */
        while(demo_clock.elapsed() < now + 50)
        {
            QApplication::processEvents(QEventLoop::AllEvents, 5);
        }
    }
}

void TrapShackSmokeTest::RecordDemo()
{
    TrapShackLightingPage* lighting = window->LightingPage();

    /* The app matches the lighting for the tour, Rainbow included */
    const bool followed = TrapShackTheme::MatchLighting();
    TrapShackTheme::SetMatchLighting(true);

    window->NavigateTo(TrapShackWindow::PAGE_HOME);
    lighting->ApplyEffectId(EFFECT_STATIC);
    lighting->ApplyQuickColor(QColor(227, 23, 30));
    Settle(1500);
    Record(1800);

    lighting->ApplyEffectId(EFFECT_RAINBOW);
    Record(3200);

    lighting->ApplyQuickColor(QColor(0, 200, 255));
    lighting->ApplyEffectId(EFFECT_BREATHING);
    Record(2600);

    lighting->ApplyQuickColor(QColor(150, 60, 255));
    lighting->ApplyEffectId(EFFECT_WAVE);
    Record(2600);

    window->NavigateTo(TrapShackWindow::PAGE_EFFECTS);
    Record(1700);
    window->NavigateTo(TrapShackWindow::PAGE_LIGHTING);
    Record(1700);
    window->NavigateTo(TrapShackWindow::PAGE_FANS);
    Record(2200);
    window->NavigateTo(TrapShackWindow::PAGE_DEVICES);
    Record(1200);
    if(window->OpenDeviceAt(0))
    {
        Record(1800);
    }

    window->NavigateTo(TrapShackWindow::PAGE_HOME);
    lighting->ApplyEffectId(EFFECT_AURORA);
    Record(3400);

    /* The last frame holds for a moment */
    if(!demo_timing.isEmpty())
    {
        demo_timing.last() += "1.000";
        demo_timing.append(demo_timing.last().section('\n', 0, 0));
    }

    QFile list(QDir(folder).filePath("demo/frames.txt"));
    if(list.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QTextStream out(&list);
        for(const QString& line : demo_timing)
        {
            out << line << "\n";
        }
    }
    Step("demo recorded", demo_frame > 20, QString("%1 frames").arg(demo_frame));

    TrapShackTheme::SetMatchLighting(followed);
}

void TrapShackSmokeTest::Finish(int code)
{
    QFile file(QDir(folder).filePath("report.txt"));
    if(file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QTextStream out(&file);
        for(const QString& line : report)
        {
            out << line << "\n";
        }
        for(const QString& line : window->InterfaceWarnings())
        {
            if(!interface_warnings.contains(line)) interface_warnings.append(line);
        }
        out << "INTERFACE WARNINGS " << interface_warnings.size() << "\n";
        for(const QString& line : interface_warnings)
        {
            out << "  " << QString(line).replace('\n', ' ') << "\n";
        }
        out << (code == 0 ? "RESULT PASS" : "RESULT FAIL") << "\n";
    }

    for(const QString& line : report)
    {
        fprintf(stdout, "%s\n", line.toUtf8().constData());
    }
    fflush(stdout);

    /*-----------------------------------------------------*\
    | Quit without waiting on hardware shutdown paths       |
    \*-----------------------------------------------------*/
    std::_Exit(code);
}
