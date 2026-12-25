/*---------------------------------------------------------*\
| TrapShackGamingView.cpp                                   |
|                                                           |
|   Temperatures while you play                             |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackGamingView.h"
#include "TrapShackCovered.h"
#include "TrapShackFanClient.h"
#include "TrapShackFansPage.h"
#include "TrapShackHeat.h"
#include "TrapShackLogo.h"
#include "TrapShackSmokeTest.h"
#include "TrapShackTheme.h"

#include <QActionGroup>
#include <QCloseEvent>
#include <QGuiApplication>
#include <QJsonArray>
#include <QLocale>
#include <QMap>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QSettings>
#include <QToolButton>
#include <functional>

static const int READ_EVERY_MS  = 2000;
static const int WIDE           = 322;
static const int HEAD           = 40;
static const int PART           = 30;
static const int LINE           = 23;
static const int FOOT           = 12;
static const int CELL           = 96;       /* small: one temperature */
static const int CELL_HEIGHT    = 58;
static const int BUTTON         = 26;

/* Of the icon font that comes with Windows */
static const ushort PINNED      = 0xE840;
static const ushort PIN         = 0xE718;
static const ushort SMALLER     = 0xE73F;
static const ushort LARGER      = 0xE740;
static const ushort RESTART     = 0xE777;
static const ushort OPEN_APP    = 0xE8A7;
static const ushort CHOICES     = 0xE713;

static const QMap<QString, QString> CALLED { { "cpu", "CPU" }, { "gpu", "GPU" }, { "memory", "Memory" }, { "cooling", "Cooling" }, { "board", "Motherboard" }, { "drive", "Drives" } };

/*---------------------------------------------------------*\
| The lines                                                 |
\*---------------------------------------------------------*/
static QColor Tone(const QString& heat, double celsius)
{
    const TrapShackHeat::Scale* scale = TrapShackHeat::Of(heat.toStdString());

    if(scale == nullptr)
    {
        return(TrapShackTheme::TextPrimary());
    }
    const TrapShackHeat::Colour colour = TrapShackHeat::Paint(*scale, celsius);
    return(QColor(colour.r, colour.g, colour.b));
}

static QString Said(double value, const QString& unit, bool fahrenheit)
{
    if(unit == "C")   return(QString("%1 %2").arg(qRound(fahrenheit ? value * 1.8 + 32.0 : value)).arg(fahrenheit ? "°F" : "°C"));
    if(unit == "MHz") return(value >= 1000.0 ? QString("%1 GHz").arg(value / 1000.0, 0, 'f', 2) : QString("%1 MHz").arg(qRound(value)));
    if(unit == "RPM") return(QString("%1 RPM").arg(QLocale(QLocale::English).toString(qRound(value))));
    if(unit == "GB")  return(QString("%1 GB").arg(value, 0, 'f', 1));
    return(QString("%1 %2").arg(qRound(value)).arg(unit));
}

QVector<TrapShackGamingView::Row> TrapShackGamingView::Rows(const QJsonObject& sensors, bool fahrenheit, bool small, const QStringList& hidden)
{
    /* What a glance is for; a whole list is on the Monitoring page */
    static const QMap<QString, QStringList> SHOWN
    {
        { "cpu",    { "Temperature", "Load", "Fastest Core", "Power" } },
        { "gpu",    { "Temperature", "Hot Spot", "Memory Heat", "Load", "Clock", "Power", "Memory Used" } },
        { "memory", { "In Use" } },
        { "board",  { "VRM", "Chipset" } }
    };
    static const int MOST_FANS = 4;

    QVector<Row> rows;
    QString      part_before;
    QStringList  seen;

    for(const QJsonValue& entry : sensors.value("parts").toArray())
    {
        const QJsonObject part = entry.toObject();
        const QString     kind = part.value("kind").toString();

        /* A second graphics card is the one inside the processor */
        if((kind == "cpu" || kind == "gpu") && seen.contains(kind))
        {
            continue;
        }
        seen << kind;

        if(!small && hidden.contains(kind))
        {
            continue;
        }

        int fans = 0;

        for(const QJsonValue& item : part.value("readings").toArray())
        {
            const QJsonObject reading = item.toObject();
            const QString     name    = reading.value("name").toString();
            const QString     unit    = reading.value("unit").toString();
            const QString     heat    = reading.value("heat").toString();
            const double      value   = reading.value("value").toDouble();
            const double      high    = reading.value("high").toDouble();

            if(small)
            {
                if((kind == "cpu" || kind == "gpu") && name == "Temperature")
                {
                    rows.append({ CALLED[kind], Said(value, unit, fahrenheit), QString(), Tone(heat, value), QColor() });
                }
                else if(heat == "liquid")
                {
                    rows.append({ "Liquid", Said(value, unit, fahrenheit), QString(), Tone(heat, value), QColor() });
                }
                continue;
            }

            if((SHOWN.contains(kind) && !SHOWN[kind].contains(name)) || (unit == "RPM" && ++fans > MOST_FANS))
            {
                continue;
            }
            if(part_before != kind)
            {
                rows.append({ CALLED.value(kind, part.value("name").toString()), QString(), QString(), QColor(), QColor() });
                part_before = kind;
            }
            rows.append({ kind == "drive" ? part.value("name").toString() : name, Said(value, unit, fahrenheit), Said(high, unit, fahrenheit), Tone(heat, value), Tone(heat, high) });
        }
    }
    return(rows);
}

/*---------------------------------------------------------*\
| The window                                                |
\*---------------------------------------------------------*/
TrapShackGamingView::TrapShackGamingView(QWidget* parent) : QWidget(parent, Qt::Window | Qt::FramelessWindowHint)
{
    QSettings* settings = TrapShackTheme::Settings();

    setObjectName("GamingView");
    setWindowTitle("TrapShack RGB Gaming View");
    setAttribute(Qt::WA_OpaquePaintEvent);

    size_button    = AddButton(SMALLER, QString());
    pin_button     = AddButton(PINNED, QString());
    restart_button = AddButton(RESTART, "Start the highest over");
    back_button    = AddButton(OPEN_APP, "Back to the whole app");

    menu_button    = AddButton(CHOICES, "What it shows, and how large");

    connect(size_button,    &QToolButton::clicked, this, [this]() { SetSmall(!small); });
    connect(menu_button,    &QToolButton::clicked, this, [this]() { Choose(menu_button->mapToGlobal(QPoint(0, menu_button->height()))); });
    connect(pin_button,     &QToolButton::clicked, this, [this]() { SetOnTop(!on_top); });
    connect(restart_button, &QToolButton::clicked, this, [this]() { Ask(true); });
    connect(back_button,    &QToolButton::clicked, this, &TrapShackGamingView::Back);

    client = new TrapShackFanClient(this);
    connect(client, &TrapShackFanClient::Reply,       this, &TrapShackGamingView::Show);
    connect(client, &TrapShackFanClient::Unreachable, this, [this]() { Show(QJsonObject()); });

    timer.setInterval(READ_EVERY_MS);
    timer.setTimerType(Qt::CoarseTimer);
    connect(&timer, &QTimer::timeout, this, [this]() { if(!TrapShackCovered::Unseen(this)) Ask(); emit Read(); });
    timer.start();

    hidden = settings->value("gaming/hidden").toStringList();
    SetScale(settings->value("gaming/scale", 100).toInt());
    SetSeen(settings->value("gaming/seen", 100).toInt());
    SetOnTop(settings->value("gaming/on_top", true).toBool());
    SetSmall(settings->value("gaming/small", false).toBool());
    move(settings->value("gaming/at", QGuiApplication::primaryScreen()->availableGeometry().topRight() - QPoint(WIDE + 24, -24)).toPoint());
    KeepOnScreen();
    Ask();
}

QToolButton* TrapShackGamingView::AddButton(ushort glyph, const QString& tip)
{
    QToolButton* button = new QToolButton(this);
    QFont        font("Segoe MDL2 Assets");

    font.setPixelSize(13);
    button->setFont(font);
    button->setText(QChar(glyph));
    button->setToolTip(tip);
    button->setAccessibleName(tip);
    button->setCursor(Qt::PointingHandCursor);
    return(button);
}

void TrapShackGamingView::Ask(bool restart)
{
    if(TrapShackSmokeTest::Enabled())
    {
        Show(TrapShackFansPage::SampleSensors());
        return;
    }
    client->Send(QJsonObject { { "cmd", "sensors" }, { "restart", restart } });
}

void TrapShackGamingView::Show(const QJsonObject& sensors)
{
    const bool         gone = !sensors.value("ok").toBool();
    const QVector<Row> now  = gone ? QVector<Row>() : Rows(sensors, TrapShackTheme::Settings()->value("ui/fahrenheit", false).toBool(), small, hidden);

    last = sensors;
    if(now == rows && gone == missing)
    {
        return;
    }

    const bool taller = now.size() != rows.size() || gone != missing;
    rows    = now;
    missing = gone;
    if(taller) Fit();
    update();
}

void TrapShackGamingView::SetSmall(bool on)
{
    small = on;
    TrapShackTheme::Settings()->setValue("gaming/small", on);

    size_button->setText(QChar(on ? LARGER : SMALLER));
    size_button->setToolTip(on ? "Show everything" : "Only the temperatures");
    size_button->setAccessibleName(size_button->toolTip());
    restart_button->setVisible(!on);
    pin_button->setVisible(!on);
    Refill();
}

/* The same readings, shown another way */
void TrapShackGamingView::Refill()
{
    if(!last.isEmpty()) rows = Rows(last, TrapShackTheme::Settings()->value("ui/fahrenheit", false).toBool(), small, hidden);
    Fit();
    KeepOnScreen();
    update();
}

void TrapShackGamingView::SetScale(int percent)
{
    scale = qBound(75, percent, 200);
    TrapShackTheme::Settings()->setValue("gaming/scale", scale);

    for(QToolButton* button : { size_button, pin_button, restart_button, back_button, menu_button })
    {
        button->setFixedSize(Px(BUTTON), Px(BUTTON));
        button->setStyleSheet(QString("QToolButton { font-family: 'Segoe MDL2 Assets'; font-size: %1px; color: #C8C8CC; background: transparent; border: none; border-radius: %2px; padding: 0; }"
                                      "QToolButton:hover, QToolButton:focus { color: #FFFFFF; background: #26262B; }").arg(Px(13)).arg(Px(6)));
    }
    Refill();
}

void TrapShackGamingView::SetSeen(int percent)
{
    percent = qBound(40, percent, 100);
    TrapShackTheme::Settings()->setValue("gaming/seen", percent);
    setWindowOpacity(percent / 100.0);
}

void TrapShackGamingView::SetHidden(const QStringList& kinds)
{
    hidden = kinds;
    TrapShackTheme::Settings()->setValue("gaming/hidden", hidden);
    Refill();
}

/* What it shows and how it looks: the button, or a right click anywhere */
void TrapShackGamingView::Choose(const QPoint& at)
{
    /* Not waited for: the view may go with the game while it is open */
    QMenu* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    const auto pick = [menu](const QString& title, const QList<QPair<QString, int>>& choices, int now, const std::function<void(int)>& chosen)
    {
        QMenu*        under = menu->addMenu(title);
        QActionGroup* one   = new QActionGroup(under);

        for(const auto& choice : choices)
        {
            QAction* action = under->addAction(choice.first);
            action->setCheckable(true);
            action->setChecked(choice.second == now);
            one->addAction(action);
            connect(action, &QAction::triggered, under, [chosen, choice]() { chosen(choice.second); });
        }
    };

    if(!small)
    {
        for(const char* kind : { "cpu", "gpu", "memory", "cooling", "board", "drive" })
        {
            QAction* action = menu->addAction(CALLED[kind]);
            action->setCheckable(true);
            action->setChecked(!hidden.contains(kind));
            connect(action, &QAction::toggled, this, [this, kind](bool on)
            {
                QStringList left_out = hidden;
                left_out.removeAll(kind);
                if(!on) left_out << kind;
                SetHidden(left_out);
            });
        }
        menu->addSeparator();
    }
    pick("Size",         { { "Small", 85 }, { "Normal", 100 }, { "Large", 125 }, { "Extra Large", 150 } }, scale, [this](int percent) { SetScale(percent); });
    pick("See-Through",  { { "Off", 100 }, { "A Little", 85 }, { "More", 70 }, { "Most", 55 } }, qRound(windowOpacity() * 100.0), [this](int percent) { SetSeen(percent); });

    QAction* top = menu->addAction("Keep on Top");
    top->setCheckable(true);
    top->setChecked(on_top);
    connect(top, &QAction::toggled, this, &TrapShackGamingView::SetOnTop);

    menu->popup(at);
}

void TrapShackGamingView::contextMenuEvent(QContextMenuEvent* event)
{
    Choose(event->globalPos());
}

void TrapShackGamingView::SetOnTop(bool on)
{
    on_top = on;
    TrapShackTheme::Settings()->setValue("gaming/on_top", on);

    pin_button->setText(QChar(on ? PINNED : PIN));
    pin_button->setToolTip(on ? "Stays over your game (borderless or windowed). Click to let other windows cover it" : "Keep it over other windows");
    pin_button->setAccessibleName(on ? "Stays on top" : "Keep on top");

    const bool shown = isVisible();
    setWindowFlag(Qt::WindowStaysOnTopHint, on);        /* hides the window */
    if(shown) show();
}

/* As tall as what it shows */
void TrapShackGamingView::Fit()
{
    if(small)
    {
        const int cells = qMax(2, (int)rows.size());
        setFixedSize(Px(cells * CELL + BUTTON + 12), Px(qMax(CELL_HEIGHT, 3 * BUTTON + 8)));
        QToolButton* column[] = { back_button, size_button, menu_button };
        for(int i = 0; i < 3; i++) column[i]->move(width() - Px(BUTTON + 5), Px(4 + i * BUTTON));
        return;
    }

    int tall = HEAD + FOOT;
    for(const Row& row : rows) tall += row.value.isEmpty() ? PART : LINE;

    setFixedSize(Px(WIDE), Px(rows.isEmpty() ? HEAD + 70 : tall));
    QToolButton* line[] = { back_button, size_button, menu_button, pin_button, restart_button };
    for(int i = 0; i < 5; i++) line[i]->move(width() - Px((i + 1) * (BUTTON + 2) + 6), Px((HEAD - BUTTON) / 2));
}

/* A monitor may be gone since last time */
void TrapShackGamingView::KeepOnScreen()
{
    QScreen*    on   = QGuiApplication::screenAt(geometry().center());
    const QRect area = (on != nullptr ? on : QGuiApplication::primaryScreen())->availableGeometry();

    move(qBound(area.left(), x(), qMax(area.left(), area.right() - width())), qBound(area.top(), y(), qMax(area.top(), area.bottom() - height())));
}

/*---------------------------------------------------------*\
| Drawing                                                   |
\*---------------------------------------------------------*/
static QFont Font(int pixels, int weight)
{
    QFont font = TrapShackTheme::UiFont(10, weight);
    font.setPixelSize(pixels);
    return(font);
}

void TrapShackGamingView::paintEvent(QPaintEvent*)
{
    QPainter painter(this);

    painter.fillRect(rect(), QColor(0x0A, 0x0A, 0x0C));
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(scale / 100.0, scale / 100.0);
    const QRect all(0, 0, qRound(width() * 100.0 / scale), qRound(height() * 100.0 / scale));

    if(rows.isEmpty())
    {
        painter.setFont(Font(13, QFont::Normal));
        painter.setPen(TrapShackTheme::TextSecondary());
        painter.drawText(small ? all.adjusted(12, 0, -BUTTON - 12, 0) : all.adjusted(16, HEAD, -16, 0), Qt::AlignCenter | Qt::TextWordWrap,
                         missing ? "Waiting for the background service" : last.isEmpty() ? "Reading your sensors" : "Nothing is picked. Right-click to choose what to show");
    }
    if(small)
    {
        PaintSmall(painter, all.height());
    }
    else
    {
        PaintRows(painter, all.width());
    }
    painter.resetTransform();

    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QColor(0x32, 0x32, 0x38));
    painter.drawRect(rect().adjusted(0, 0, -1, -1));
}

void TrapShackGamingView::PaintRows(QPainter& painter, int wide) const
{
    static const int NOW  = 88;     /* right edges of the two columns, from the right */
    static const int HIGH = 16;

    const QColor accent = TrapShackTheme::Get()->Accent();

    TrapShackLogoItem::Draw(&painter, QRectF(12, 9, 22, 22), TrapShackLogoItem::Badge, accent);
    painter.setFont(Font(14, QFont::DemiBold));
    painter.setPen(TrapShackTheme::TextPrimary());
    painter.drawText(QRect(43, 0, 150, HEAD), Qt::AlignVCenter | Qt::AlignLeft, "Gaming View");
    painter.fillRect(QRect(1, HEAD - 1, wide - 2, 1), QColor(0x24, 0x24, 0x29));

    int  y     = HEAD;
    bool first = true;

    for(const Row& row : rows)
    {
        const int tall = row.value.isEmpty() ? PART : LINE;
        const auto column = [&](int from_right) { return(QRect(wide - from_right - 90, y, 90, tall)); };

        if(row.value.isEmpty())
        {
            painter.setPen(Qt::NoPen);
            painter.setBrush(accent);
            painter.drawRoundedRect(QRectF(16, y + 11, 3, 13), 1.5, 1.5);
            painter.setFont(Font(13, QFont::DemiBold));
            painter.setPen(TrapShackTheme::TextPrimary());
            painter.drawText(QRect(26, y + 3, 180, tall), Qt::AlignVCenter | Qt::AlignLeft, row.name);

            if(first)
            {
                painter.setFont(Font(11, QFont::Normal));
                painter.setPen(TrapShackTheme::TextSecondary());
                painter.drawText(column(NOW).translated(0, 3),  Qt::AlignVCenter | Qt::AlignRight, "Now");
                painter.drawText(column(HIGH).translated(0, 3), Qt::AlignVCenter | Qt::AlignRight, "Highest");
                first = false;
            }
        }
        else
        {
            painter.setFont(Font(13, QFont::Normal));
            painter.setPen(TrapShackTheme::TextSecondary());
            const QRect said(26, y, wide - NOW - 90, tall);
            painter.drawText(said, Qt::AlignVCenter | Qt::AlignLeft, painter.fontMetrics().elidedText(row.name, Qt::ElideRight, said.width()));

            painter.setPen(row.high_tone);
            painter.drawText(column(HIGH), Qt::AlignVCenter | Qt::AlignRight, row.high);
            painter.setFont(Font(13, QFont::DemiBold));
            painter.setPen(row.tone);
            painter.drawText(column(NOW), Qt::AlignVCenter | Qt::AlignRight, row.value);
        }
        y += tall;
    }
}

void TrapShackGamingView::PaintSmall(QPainter& painter, int tall) const
{
    for(int i = 0; i < rows.size(); i++)
    {
        const QRect cell(6 + i * CELL, 0, CELL, tall);

        painter.setFont(Font(12, QFont::Normal));
        painter.setPen(TrapShackTheme::TextSecondary());
        painter.drawText(cell.adjusted(0, 14, 0, 0), Qt::AlignTop | Qt::AlignHCenter, rows[i].name);
        painter.setFont(Font(24, QFont::Bold));
        painter.setPen(rows[i].tone);
        painter.drawText(cell.adjusted(0, 30, 0, 0), Qt::AlignTop | Qt::AlignHCenter, rows[i].value);
        if(i > 0) painter.fillRect(QRect(cell.left(), 18, 1, tall - 36), QColor(0x2A, 0x2A, 0x30));
    }
}

/*---------------------------------------------------------*\
| Taken by any empty part, it moves                         |
\*---------------------------------------------------------*/
void TrapShackGamingView::mousePressEvent(QMouseEvent* event)
{
    dragging = event->button() == Qt::LeftButton;
    grip     = event->globalPosition().toPoint() - pos();
}

void TrapShackGamingView::mouseMoveEvent(QMouseEvent* event)
{
    if(dragging) move(event->globalPosition().toPoint() - grip);
}

void TrapShackGamingView::mouseReleaseEvent(QMouseEvent*)
{
    dragging = false;
    TrapShackTheme::Settings()->setValue("gaming/at", pos());
}

/* Closed from the taskbar: the app comes back, nothing is lost */
void TrapShackGamingView::closeEvent(QCloseEvent* event)
{
    if(!event->spontaneous())
    {
        return;         /* the app itself is closing */
    }
    event->ignore();
    emit Back();
}
