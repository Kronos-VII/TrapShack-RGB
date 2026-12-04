/*---------------------------------------------------------*\
| TrapShackHomePage.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackHomePage.h"
#include "TrapShackWindow.h"
#include "TrapShackLightingPage.h"
#include "TrapShackFansPage.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackRGBFont.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>

/*---------------------------------------------------------*\
| Hero                                                      |
\*---------------------------------------------------------*/
TrapShackHomeHero::TrapShackHomeHero(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(236);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    timer.setInterval(33);
    connect(&timer, &QTimer::timeout, this, [this]() { update(); });
}

void TrapShackHomeHero::SetLook(int new_effect, const QColor& new_color, int new_brightness, int new_speed)
{
    effect     = new_effect;
    color      = new_color;
    brightness = new_brightness;
    speed      = new_speed;
    UpdateTimer();
    update();
}

void TrapShackHomeHero::UpdateTimer()
{
    bool animate = isVisible() && TrapShackGlowPreview::IsAnimated(effect) && (effect != EFFECT_OFF);

    if(animate && !timer.isActive())  timer.start();
    if(!animate &&  timer.isActive()) timer.stop();
}

void TrapShackHomeHero::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    UpdateTimer();
}

void TrapShackHomeHero::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    UpdateTimer();
}

void TrapShackHomeHero::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    QRectF       area   = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal  radius = 20.0;

    QPainterPath shape;
    shape.addRoundedRect(area, radius, radius);
    painter.setClipPath(shape);

    /*-----------------------------------------------------*\
    | The effect itself, edge to edge (dark when off)       |
    \*-----------------------------------------------------*/
    double t = TrapShackGlowPreview::IsAnimated(effect) ? TrapShackGlowPreview::Now() : TrapShackGlowPreview::PosterTime(effect);

    if(effect == EFFECT_OFF)
    {
        painter.fillRect(area, QColor(0x14, 0x14, 0x18));
    }
    else
    {
        TrapShackGlowPreview::Paint(painter, area, radius, effect, color, qMax(brightness, 35), speed, t);
    }

    /*-----------------------------------------------------*\
    | Shade the left so the text reads, and the bottom so   |
    | it sits on the page                                   |
    \*-----------------------------------------------------*/
    QLinearGradient side(area.topLeft(), area.topRight());
    side.setColorAt(0.00, QColor(8, 8, 10, 235));
    side.setColorAt(0.45, QColor(8, 8, 10, 170));
    side.setColorAt(1.00, QColor(8, 8, 10, 20));
    painter.fillRect(area, side);

    QLinearGradient bottom(area.topLeft(), area.bottomLeft());
    bottom.setColorAt(0.0, QColor(0, 0, 0, 0));
    bottom.setColorAt(1.0, QColor(0, 0, 0, 90));
    painter.fillRect(area, bottom);

    painter.setClipping(false);
    painter.setPen(QPen(QColor(255, 255, 255, 18), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(shape);
}

/*---------------------------------------------------------*\
| Page                                                      |
\*---------------------------------------------------------*/
TrapShackHomePage::TrapShackHomePage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;

    QVBoxLayout* body = TrapShackUi::MakeScrollPage(this);

    TrapShackUi::MakePageHeader(body, "Home", "Everything at a glance. Pick a colour or a scene and your whole PC follows.");

    body->addWidget(BuildHero());
    body->addWidget(BuildStats());
    body->addWidget(BuildColours());
    body->addWidget(BuildScenes());
    body->addStretch(1);

    refresh_timer.setInterval(3000);
    connect(&refresh_timer, &QTimer::timeout, this, [this]()
    {
        if(!isVisible())
        {
            refresh_timer.stop();
            return;
        }
        window->FansPage()->PollOnce();
        Refresh();
    });

    connect(window->LightingPage(), &TrapShackLightingPage::LookChanged, this, [this]() { Refresh(); });
    connect(window, &TrapShackWindow::DevicesChanged,      this, [this]() { Refresh(); });
    connect(window, &TrapShackWindow::ServiceStateChanged, this, [this]() { Refresh(); });

    Refresh();
}

QWidget* TrapShackHomePage::BuildHero()
{
    QWidget*        holder = new QWidget(this);
    QGridLayout*    grid   = new QGridLayout(holder);
    grid->setContentsMargins(0, 0, 0, 0);

    hero = new TrapShackHomeHero(holder);
    grid->addWidget(hero, 0, 0);

    /*-----------------------------------------------------*\
    | Text and buttons over the banner                      |
    \*-----------------------------------------------------*/
    QWidget*     over   = new QWidget(holder);
    QVBoxLayout* layout = new QVBoxLayout(over);
    layout->setContentsMargins(36, 30, 36, 30);
    layout->setSpacing(6);

    QLabel* caption = TrapShackUi::MakeSectionLabel("Now showing", over);
    hero_title      = TrapShackUi::MakeLabel("", "HomeTitle", over);
    hero_detail     = TrapShackUi::MakeLabel("", "CardText", over);

    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(10);

    QPushButton* colour  = new QPushButton("Change colour", over);
    QPushButton* effects = new QPushButton("Browse effects", over);
    power_button         = new QPushButton("Turn off", over);

    TrapShackUi::SetVariant(colour, "primary");
    TrapShackUi::SetVariant(power_button, "ghost");

    for(QPushButton* button : { colour, effects, power_button })
    {
        button->setCursor(Qt::PointingHandCursor);
    }

    connect(colour,       &QPushButton::clicked, this, [this]() { window->NavigateTo(TrapShackWindow::PAGE_LIGHTING); });
    connect(effects,      &QPushButton::clicked, this, [this]() { window->NavigateTo(TrapShackWindow::PAGE_EFFECTS); });
    connect(power_button, &QPushButton::clicked, this, [this]() { window->LightingPage()->Power(); });

    buttons->addWidget(colour);
    buttons->addWidget(effects);
    buttons->addWidget(power_button);
    buttons->addStretch(1);

    layout->addStretch(1);
    layout->addWidget(caption);
    layout->addWidget(hero_title);
    layout->addWidget(hero_detail);
    layout->addSpacing(14);
    layout->addLayout(buttons);

    grid->addWidget(over, 0, 0);
    return(holder);
}

QWidget* TrapShackHomePage::BuildStats()
{
    QWidget*     row    = new QWidget(this);
    QHBoxLayout* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(16);

    auto make_tile = [this, row, layout](const QString& title, int icon, QLabel** value, QLabel** detail, const QString& action, int page) -> QPushButton*
    {
        QFrame*      card = TrapShackUi::MakeCard(row);
        QVBoxLayout* box  = new QVBoxLayout(card);
        box->setContentsMargins(22, 20, 22, 18);
        box->setSpacing(4);

        QHBoxLayout* top = new QHBoxLayout();
        QLabel*      glyph = TrapShackUi::MakeIconLabel(icon, 18, card);
        glyph->setObjectName("TileIcon");
        top->addWidget(glyph);
        top->addSpacing(6);
        top->addWidget(TrapShackUi::MakeLabel(title, "TileTitle", card), 1);

        *value  = TrapShackUi::MakeLabel("--", "TileValue", card);
        *detail = TrapShackUi::MakeLabel("", "Hint", card);
        (*detail)->setWordWrap(true);

        QPushButton* open = new QPushButton(action, card);
        open->setCursor(Qt::PointingHandCursor);
        TrapShackUi::SetVariant(open, "link");
        connect(open, &QPushButton::clicked, this, [this, page]() { window->NavigateTo(page); });

        box->addLayout(top);
        box->addSpacing(8);
        box->addWidget(*value);
        box->addWidget(*detail);
        box->addStretch(1);
        box->addSpacing(8);
        box->addWidget(open, 0, Qt::AlignLeft);

        layout->addWidget(card, 1);
        return(open);
    };

    make_tile("Devices",     TrapShackRGBFont::controller, &devices_value, &devices_detail, "Manage devices",  TrapShackWindow::PAGE_DEVICES);
    make_tile("Fan Control", TrapShackRGBFont::cooler,     &fans_value,    &fans_detail,    "Open Fan Control", TrapShackWindow::PAGE_FANS);
    startup_button = make_tile("Startup", TrapShackRGBFont::options, &startup_value, &startup_detail, "Settings", TrapShackWindow::PAGE_SETTINGS);

    return(row);
}

QWidget* TrapShackHomePage::BuildColours()
{
    QFrame*      card   = TrapShackUi::MakeCard(this);
    QVBoxLayout* layout = new QVBoxLayout(card);
    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(14);

    QHBoxLayout* head = new QHBoxLayout();
    head->addWidget(TrapShackUi::MakeCardHeading("Quick colours", card));
    head->addStretch(1);
    QPushButton* more = new QPushButton("All colours", card);
    more->setCursor(Qt::PointingHandCursor);
    TrapShackUi::SetVariant(more, "link");
    connect(more, &QPushButton::clicked, this, [this]() { window->NavigateTo(TrapShackWindow::PAGE_LIGHTING); });
    head->addWidget(more);
    layout->addLayout(head);

    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(14);

    for(const QPair<QString, QColor>& pick : TrapShackLightingPage::QuickColors())
    {
        TrapShackSwatch* swatch = new TrapShackSwatch(pick.second, pick.first, 38, card);
        QColor           color  = pick.second;
        connect(swatch, &QAbstractButton::clicked, this, [this, color]() { window->LightingPage()->ApplyQuickColor(color); });
        row->addWidget(swatch);
    }

    row->addStretch(1);
    layout->addLayout(row);
    return(card);
}

QWidget* TrapShackHomePage::BuildScenes()
{
    QFrame*      card   = TrapShackUi::MakeCard(this);
    QVBoxLayout* layout = new QVBoxLayout(card);
    layout->setContentsMargins(24, 22, 24, 24);
    layout->setSpacing(14);

    QHBoxLayout* head = new QHBoxLayout();
    head->addWidget(TrapShackUi::MakeCardHeading("Scenes", card));
    head->addStretch(1);
    QPushButton* more = new QPushButton("All effects", card);
    more->setCursor(Qt::PointingHandCursor);
    TrapShackUi::SetVariant(more, "link");
    connect(more, &QPushButton::clicked, this, [this]() { window->NavigateTo(TrapShackWindow::PAGE_EFFECTS); });
    head->addWidget(more);
    layout->addLayout(head);

    QGridLayout* grid = new QGridLayout();
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(12);

    const int scenes[] = { EFFECT_RAINBOW, EFFECT_AURORA, EFFECT_FIRE, EFFECT_OCEAN, EFFECT_NEON, EFFECT_SUNSET, EFFECT_GALAXY, EFFECT_WAVE };
    int index = 0;

    for(int id : scenes)
    {
        TrapShackEffectTile* tile = new TrapShackEffectTile(id, QString::fromStdString(TrapShackLighting::Effect(id).name), card);
        connect(tile, &QAbstractButton::clicked, this, [this, id]() { window->LightingPage()->ApplyEffectId(id); });
        grid->addWidget(tile, index / 4, index % 4);
        index++;
    }

    layout->addLayout(grid);
    return(card);
}

void TrapShackHomePage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    window->FansPage()->PollOnce();
    Refresh();
    refresh_timer.start();
}

void TrapShackHomePage::Refresh()
{
    TrapShackLightingPage* lighting = window->LightingPage();

    /*-----------------------------------------------------*\
    | Banner                                                |
    \*-----------------------------------------------------*/
    hero->SetLook(lighting->CurrentEffect(), lighting->CurrentColor(), lighting->CurrentBrightness(), lighting->CurrentSpeed());
    hero_title->setText(lighting->LookTitle());
    hero_detail->setText(lighting->LookDetail());
    power_button->setText(lighting->IsOn() ? QString("Turn off") : QString("Turn on"));

    /*-----------------------------------------------------*\
    | Devices                                               |
    \*-----------------------------------------------------*/
    std::size_t count = window->Controllers().size();
    devices_value->setText(QString::number(count));
    devices_detail->setText(count == 0 ? QString("Looking for your devices...")
                                       : QString("%1 connected and following your lighting").arg(count == 1 ? QString("1 device") : QString("%1 devices").arg(count)));

    /*-----------------------------------------------------*\
    | Fans                                                  |
    \*-----------------------------------------------------*/
    TrapShackFansPage* fans   = window->FansPage();
    QString            preset = fans->HomePreset();

    if(preset.isEmpty())
    {
        fans_value->setText("--");
        fans_detail->setText("Quiet, Balanced and Performance presets for every fan.");
    }
    else if(!fans->HomeEnabled())
    {
        fans_value->setText("Off");
        fans_detail->setText("Your BIOS is running the fans.");
    }
    else
    {
        QString name = preset.left(1).toUpper() + preset.mid(1);
        if(preset == "full") name = "Full speed";

        fans_value->setText(name);

        QStringList bits;
        if(fans->HomeCpu() >= 0) bits << QString("CPU %1°C").arg(qRound(fans->HomeCpu()));
        if(fans->HomeGpu() >= 0) bits << QString("GPU %1°C").arg(qRound(fans->HomeGpu()));
        bits << QString("%1 fan%2").arg(fans->HomeFanCount()).arg(fans->HomeFanCount() == 1 ? "" : "s");
        fans_detail->setText(bits.join("  ·  "));
    }

    /*-----------------------------------------------------*\
    | Startup                                               |
    \*-----------------------------------------------------*/
    bool service = window->IsServiceMode();
    startup_value->setText(service ? QString("On") : QString("Off"));
    startup_detail->setText(service ? QString("Your lighting and fans come back at startup and after sleep, with the app closed.")
                                    : QString("Turn on the background service so your lighting comes back at startup."));
}
