/*---------------------------------------------------------*\
| TrapShackLightingPage.cpp                                 |
|                                                           |
|   One-click lighting page                                 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackNames.h"
#include "TrapShackLightingPage.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"
#include "TrapShackColorPicker.h"
#include "TrapShackSync.h"
#include "ResourceManager.h"
#include "SettingsManager.h"

#include <QButtonGroup>
#include <QEvent>
#include <QResizeEvent>
#include <QFontMetrics>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QSlider>
#include <QStringList>
#include <QVBoxLayout>
#include <algorithm>

/*---------------------------------------------------------*\
| Quick picks                                               |
\*---------------------------------------------------------*/
struct QuickPick
{
    const char* name;
    QColor      color;
};

static const QuickPick quick_picks[] =
{
    /*-----------------------------------------------------*\
    | Pure, LED-true colours. LEDs have no gamma, so any    |
    | green or blue mixed into red shows as pink, and a     |
    | dimmed red shows as salmon: keep primaries pure.      |
    \*-----------------------------------------------------*/
    { "Red",            QColor(0xFF, 0x00, 0x00) },
    { "Orange",         QColor(0xFF, 0x40, 0x00) },
    { "Yellow",         QColor(0xFF, 0xC0, 0x00) },
    { "Lime",           QColor(0x80, 0xFF, 0x00) },
    { "Green",          QColor(0x00, 0xFF, 0x00) },
    { "Cyan",           QColor(0x00, 0xFF, 0xFF) },
    { "Sky",            QColor(0x00, 0x80, 0xFF) },
    { "Blue",           QColor(0x00, 0x00, 0xFF) },
    { "Purple",         QColor(0x80, 0x00, 0xFF) },
    { "Magenta",        QColor(0xFF, 0x00, 0xFF) },
    { "Pink",           QColor(0xFF, 0x00, 0x60) },
    { "White",          QColor(0xFF, 0xFF, 0xFF) },
};

QVector<QPair<QString, QColor>> TrapShackLightingPage::QuickColors()
{
    QVector<QPair<QString, QColor>> colors;

    for(const QuickPick& pick : quick_picks)
    {
        colors.append(QPair<QString, QColor>(QString(pick.name), pick.color));
    }

    return(colors);
}

static QColor ToQColor(RGBColor color)
{
    return(QColor(RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color)));
}

static RGBColor ToRGB(const QColor& color)
{
    QColor rgb = color.toRgb();

    return(ToRGBColor((unsigned int)rgb.red(), (unsigned int)rgb.green(), (unsigned int)rgb.blue()));
}

/* A quick pick's own name; a color from the wheel gets a plain one, not a hex code */
static QString NameOf(const QColor& color)
{
    for(const QuickPick& pick : quick_picks)
    {
        if(pick.color.rgb() == color.rgb())
        {
            return(pick.name);
        }
    }

    const int   hue = color.hsvHue();
    const float sat = color.hsvSaturationF();
    const float val = color.valueF();

    if(val < 0.18f)                return("Black");
    if(sat < 0.18f)                return((val > 0.8f) ? "White" : "Gray");
    if(sat < 0.45f && val > 0.85f) return((hue >= 15 && hue < 70) ? "Warm White" : "Pastel");
    if(hue < 12 || hue >= 345)     return("Red");
    if(hue < 38)                   return("Orange");
    if(hue < 62)                   return("Yellow");
    if(hue < 95)                   return("Lime");
    if(hue < 150)                  return("Green");
    if(hue < 175)                  return("Teal");
    if(hue < 200)                  return("Cyan");
    if(hue < 245)                  return("Blue");
    if(hue < 275)                  return("Purple");
    if(hue < 315)                  return("Magenta");
    return("Pink");
}

/*---------------------------------------------------------*\
| Construction                                              |
\*---------------------------------------------------------*/
TrapShackLightingPage::TrapShackLightingPage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;

    find_timer.setInterval(400);
    connect(&find_timer, &QTimer::timeout, this, &TrapShackLightingPage::onFindTimer);

    LoadState();

    QVBoxLayout* body   = TrapShackUi::MakeScrollPage(this);
    QHBoxLayout* header = TrapShackUi::MakePageHeader(body, "Color",
                            "One color for every device. It comes back on its own every time your PC starts.");

    saved_label = new QLabel(this);
    saved_label->setObjectName("Hint");
    saved_label->setTextFormat(Qt::RichText);
    header->addWidget(saved_label, 0, Qt::AlignBottom | Qt::AlignRight);

    /*-----------------------------------------------------*\
    | Now showing, colour (with brightness), devices        |
    \*-----------------------------------------------------*/
    /*-----------------------------------------------------*\
    | The look itself now shows in the Now playing bar at   |
    | the bottom of every page; the card stays (hidden) to  |
    | keep its state in one place                           |
    \*-----------------------------------------------------*/
    QWidget* hero_card = BuildHeroCard();
    hero_card->setVisible(false);
    body->addWidget(hero_card);
    body->addWidget(BuildColorCard());
    body->addWidget(BuildDevicesCard());
    body->addStretch(1);

    /*-----------------------------------------------------*\
    | Effects page content: built here so there is one      |
    | source of truth, shown by TrapShackEffectsPage        |
    \*-----------------------------------------------------*/
    effects_panel = new QWidget(this);
    effects_panel->setObjectName("EffectsPanel");

    effect_buttons = new QButtonGroup(this);
    effect_buttons->setExclusive(true);

    QVBoxLayout* effects_layout = new QVBoxLayout(effects_panel);
    effects_layout->setContentsMargins(0, 0, 0, 0);
    effects_layout->setSpacing(20);

    effects_layout->addWidget(BuildEffectGroup(EFFECT_GROUP_COLOR, "Your color", "Moves in the color you pick on the Lighting page"));
    effects_layout->addWidget(BuildEffectGroup(EFFECT_GROUP_SCENE, "Scenes", "Bring their own colors"));
    effects_layout->addWidget(BuildSpeedCard());
    effects_layout->addStretch(1);
    effects_panel->hide();

    /*-----------------------------------------------------*\
    | Timers                                                |
    \*-----------------------------------------------------*/
    live_timer.setSingleShot(true);
    live_timer.setInterval(50);
    final_timer.setSingleShot(true);

    connect(&live_timer,  &QTimer::timeout, this, &TrapShackLightingPage::onLiveTimer);
    connect(&final_timer, &QTimer::timeout, this, &TrapShackLightingPage::onFinalTimer);

    connect(window, &TrapShackWindow::DevicesChanged,        this, &TrapShackLightingPage::onDevicesChanged);
    connect(window, &TrapShackWindow::DetectionStateChanged, this, &TrapShackLightingPage::onDetectionStateChanged);
    connect(window, &TrapShackWindow::BootLightingSaved,     this, &TrapShackLightingPage::onBootLightingSaved);

    /*-----------------------------------------------------*\
    | Show the saved look without re-applying it            |
    \*-----------------------------------------------------*/
    SetColor(ToQColor(state.color), false);
    SelectEffect(state.effect);

    brightness_slider->blockSignals(true);
    brightness_slider->setValue(state.brightness);
    brightness_slider->blockSignals(false);
    brightness_value->setText(QString("%1%").arg(state.brightness));

    speed_slider->blockSignals(true);
    speed_slider->setValue(state.speed);
    speed_slider->blockSignals(false);
    speed_value->setText(QString("%1%").arg(state.speed));

    UpdateAdjustAvailability();
    UpdateHero();
}

/*---------------------------------------------------------*\
| Live preview banner                                       |
\*---------------------------------------------------------*/
QString TrapShackLightingPage::Named(int id, const QColor& color, const QColor& second)
{
    const TrapShackEffect& effect = TrapShackLighting::Effect(id);

    if(id == EFFECT_OFF)
    {
        return("Lights off");
    }

    QString words = QString::fromStdString(effect.name);

    if(effect.uses_color)
    {
        words += "  ·  " + NameOf(color);
    }
    if(TrapShackLighting::TakesSecond(id) && (second.alpha() > 0))
    {
        words += " & " + NameOf(second);
    }
    return(words);
}

void TrapShackLightingPage::UpdateHero()
{
    if(hero == nullptr)
    {
        return;
    }

    const TrapShackEffect& effect = TrapShackLighting::Effect(state.effect);

    const QColor  color = ToQColor(state.color);
    const QString title = Named(state.effect, color, state.two_colors ? SecondColor() : QColor(Qt::transparent));

    std::size_t count = window->Controllers().size();
    QStringList details;

    details << ((count == 0) ? QString("Looking for devices") : QString("%1 device%2").arg(count).arg(count == 1 ? QString() : QString("s")));

    if(state.effect != EFFECT_OFF)
    {
        details << QString("Brightness %1%").arg(state.brightness);

        if(effect.uses_speed)
        {
            details << QString("Speed %1%").arg(state.speed);
        }

        if(sync_enabled && TrapShackSync::IsAnimated(state.effect))
        {
            details << QString("In sync");
        }
    }

    hero->SetState(state.effect, color, state.brightness, state.speed);
    hero_title->setText(title);
    hero_detail->setText(details.join(QString("   ·   ")));
    power_button->setText((state.effect == EFFECT_OFF) ? QString("Turn on") : QString("Turn off"));

    look_title = title;
    emit LookChanged();
}

QColor TrapShackLightingPage::CurrentColor() const
{
    return(QColor(RGBGetRValue(state.color), RGBGetGValue(state.color), RGBGetBValue(state.color)));
}

bool TrapShackLightingPage::IsOn() const
{
    return(state.effect != EFFECT_OFF);
}

void TrapShackLightingPage::SetBrightness(int value)
{
    if(brightness_slider != nullptr && brightness_slider->value() != value)
    {
        brightness_slider->setValue(value);
    }
}

QStringList TrapShackLightingPage::RecentColors() const
{
    return(TrapShackTheme::Settings()->value("lighting/recent").toStringList());
}

void TrapShackLightingPage::Find(RGBController* controller)
{
    StopFinding();

    if(TrapShackBlink::Mode(controller) < 0)
    {
        return;
    }

    /* A change that is still on its way goes first, or it would end the blinking */
    if(final_timer.isActive())
    {
        final_timer.stop();
        onFinalTimer();
    }

    found     = controller;
    found_key = TrapShackLighting::ControllerKey(controller);
    find_step = 0;
    blink     = std::make_unique<TrapShackBlink>(controller);
    PushSyncConfig(false);
    find_timer.start();
    emit FindingChanged();
}

void TrapShackLightingPage::StopFinding()
{
    if(found == nullptr)
    {
        return;
    }

    find_timer.stop();

    /* A rescan makes every device anew: then there is nothing to put back */
    const std::vector<RGBController*> controllers = window->Controllers();

    if(!window->IsDetecting() && (std::find(controllers.begin(), controllers.end(), found) != controllers.end()))
    {
        blink->PutBack();
    }

    blink.reset();
    found = nullptr;
    PushSyncConfig(false);
    emit FindingChanged();
}

void TrapShackLightingPage::onFindTimer()
{
    static const int BLINKS = 4;

    const std::vector<RGBController*> controllers = window->Controllers();

    if((find_step == BLINKS * 2) || window->IsDetecting() || (std::find(controllers.begin(), controllers.end(), found) == controllers.end()))
    {
        StopFinding();
        return;
    }

    blink->Show(find_step % 2 == 0);
    find_step++;
}

void TrapShackLightingPage::SetDeviceIncluded(const QString& key, bool included)
{
    StopFinding();

    for(QPushButton* chip : chips_container->findChildren<QPushButton*>())
    {
        if(chip->property("device_key").toString() == key)
        {
            chip->setChecked(included);
            return;
        }
    }
}

bool TrapShackLightingPage::TakeOwn(RGBController* controller)
{
    const QString key = QString::fromStdString(TrapShackLighting::ControllerKey(controller));

    SetDeviceIncluded(key, false);

    if(!own_looks.contains(key))
    {
        return(false);
    }

    TrapShackKept::PutBack(own_looks.take(key).toString().toStdString(), controller);
    SaveState();
    return(true);
}

/*---------------------------------------------------------*\
| The lights switch is for every light: a device with its   |
| own colors goes dark too, and is then as it was           |
\*---------------------------------------------------------*/
void TrapShackLightingPage::LightOwn(RGBController* controller, const QString& key)
{
    if(IsOn() && own_looks.contains(key))
    {
        TrapShackKept::PutBack(own_looks.take(key).toString().toStdString(), controller);
    }
    else if(!IsOn() && !own_looks.contains(key))
    {
        own_looks[key] = QString::fromStdString(TrapShackKept::Of(controller));
        TrapShackLighting::Apply(controller, state, TrapShackLighting::APPLY_FINAL);
    }
}

void TrapShackLightingPage::SetSpeed(int value)
{
    if(speed_slider != nullptr && speed_slider->value() != value)
    {
        speed_slider->setValue(value);
    }
}

void TrapShackLightingPage::SetReverse(bool reverse)
{
    if(state.reverse != reverse)
    {
        state.reverse = reverse;
        QueueApply(true);
        UpdateHero();
    }
}

QColor TrapShackLightingPage::SecondColor() const
{
    return(ToQColor(state.second));
}

void TrapShackLightingPage::SetTwoColors(bool on)
{
    if(state.two_colors == on)
    {
        return;
    }

    /* Twice the same would show nothing */
    if(on && (state.second == state.color))
    {
        state.second = (state.color == ToRGB(Qt::blue)) ? ToRGB(Qt::red) : ToRGB(Qt::blue);
    }

    state.two_colors = on;
    QueueApply(true);
    UpdateHero();
}

void TrapShackLightingPage::SwapColors()
{
    const QColor first = ToQColor(state.color);
    state.color = state.second;
    state.second = ToRGB(first);
    SetColor(ToQColor(state.color), false);
    QueueApply(true);
    UpdateHero();
}

/* settled: not while it is still dragged across the wheel */
void TrapShackLightingPage::SetSecondColor(const QColor& color, bool settled)
{
    state.second = ToRGB(color);
    QueueApply(settled);
    UpdateHero();
}

/*---------------------------------------------------------*\
| Cards                                                     |
\*---------------------------------------------------------*/
QWidget* TrapShackLightingPage::BuildHeroCard()
{
    QFrame*         card    = new QFrame(this);
    QHBoxLayout*    row     = new QHBoxLayout(card);
    QVBoxLayout*    text    = new QVBoxLayout();

    card->setObjectName("HeroCard");
    row->setContentsMargins(16, 16, 22, 16);
    row->setSpacing(22);
    text->setSpacing(2);

    hero = new TrapShackGlowPreview(card);
    hero->setFixedSize(212, 72);      /* wide: moving effects show their motion */
    hero->SetCornerRadius(16.0);

    hero_title  = TrapShackUi::MakeLabel("", "HeroTitle", card);
    hero_detail = TrapShackUi::MakeLabel("", "HeroDetail", card);

    text->addStretch(1);
    text->addWidget(TrapShackUi::MakeSectionLabel("Now showing", card));
    text->addSpacing(2);
    text->addWidget(hero_title);
    text->addWidget(hero_detail);
    text->addStretch(1);

    QPushButton* change = new QPushButton("Change effect", card);
    change->setCursor(Qt::PointingHandCursor);
    connect(change, &QPushButton::clicked, this, [this]() { window->NavigateTo(TrapShackWindow::PAGE_EFFECTS); });

    power_button = new QPushButton("Turn off", card);
    power_button->setCursor(Qt::PointingHandCursor);
    power_button->setMinimumWidth(96);
    TrapShackUi::SetVariant(power_button, "ghost");
    connect(power_button, &QPushButton::clicked, this, &TrapShackLightingPage::TogglePower);

    row->addWidget(hero, 0, Qt::AlignVCenter);
    row->addLayout(text, 1);
    row->addWidget(power_button, 0, Qt::AlignVCenter);
    row->addWidget(change, 0, Qt::AlignVCenter);

    return(card);
}

QWidget* TrapShackLightingPage::BuildColorCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    outer   = new QVBoxLayout(card);

    outer->setContentsMargins(24, 22, 24, 24);
    outer->setSpacing(16);

    outer->addWidget(TrapShackUi::MakeCardHeading("Color", card));

    color_layout = new QBoxLayout(QBoxLayout::LeftToRight);
    color_layout->setSpacing(32);

    /*-----------------------------------------------------*\
    | Picker                                                |
    \*-----------------------------------------------------*/
    wheel = new TrapShackColorPicker(card);
    wheel->setFixedSize(340, 290);
    color_layout->addWidget(wheel, 0, Qt::AlignTop | Qt::AlignHCenter);

    connect(wheel, &TrapShackColorPicker::colorChanged, this, &TrapShackLightingPage::onWheelColorChanged);

    QVBoxLayout* side = new QVBoxLayout();
    side->setSpacing(12);

    /*-----------------------------------------------------*\
    | Quick picks                                           |
    \*-----------------------------------------------------*/
    side->addWidget(TrapShackUi::MakeLabel("Quick picks", "CardText", card));

    QGridLayout* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(14);

    int index = 0;

    for(const QuickPick& pick : quick_picks)
    {
        TrapShackSwatch* swatch = new TrapShackSwatch(pick.color, pick.name, 36, card);

        connect(swatch, &QAbstractButton::clicked, this, &TrapShackLightingPage::onSwatchClicked);

        grid->addWidget(swatch, 0, index, Qt::AlignCenter);     /* one row: fills the card */
        swatches.append(swatch);
        index++;
    }

    QHBoxLayout* grid_row = new QHBoxLayout();
    grid_row->addLayout(grid);
    grid_row->addStretch(1);
    side->addLayout(grid_row);

    /*-----------------------------------------------------*\
    | Current colour + hex                                  |
    \*-----------------------------------------------------*/
    QHBoxLayout* hex_row = new QHBoxLayout();
    hex_row->setSpacing(10);

    current_swatch = new TrapShackSwatch(ToQColor(state.color), "Current color", 28, card);
    current_swatch->setCheckable(false);
    current_swatch->setAttribute(Qt::WA_TransparentForMouseEvents);
    current_swatch->setCursor(Qt::ArrowCursor);

    hex_edit = new QLineEdit(card);
    hex_edit->setMaxLength(7);
    hex_edit->setFixedWidth(132);
    hex_edit->setPlaceholderText("#FF0000");
    hex_edit->setToolTip("Type a hex color and press Enter");
    hex_edit->setValidator(new QRegularExpressionValidator(QRegularExpression("#?[0-9A-Fa-f]{0,6}"), hex_edit));

    connect(hex_edit, &QLineEdit::editingFinished, this, &TrapShackLightingPage::onHexEdited);

    hex_row->addWidget(current_swatch);
    hex_row->addWidget(hex_edit);
    hex_row->addStretch(1);
    side->addSpacing(4);
    side->addLayout(hex_row);

    /*-----------------------------------------------------*\
    | Recent: your own colours from before, one click away  |
    \*-----------------------------------------------------*/
    recent_host   = new QWidget(card);
    recent_layout = new QHBoxLayout(recent_host);
    recent_layout->setContentsMargins(0, 6, 0, 0);
    recent_layout->setSpacing(12);
    side->addWidget(recent_host);
    RefreshRecent();

    side->addStretch(1);

    /*-----------------------------------------------------*\
    | Brightness                                            |
    \*-----------------------------------------------------*/
    side->addWidget(TrapShackUi::MakeDivider(card));
    side->addSpacing(4);

    QHBoxLayout* brightness_row = new QHBoxLayout();
    brightness_row->setSpacing(16);

    QLabel* brightness_label = TrapShackUi::MakeLabel("Brightness", "CardTitle", card);

    brightness_slider = new QSlider(Qt::Horizontal, card);
    brightness_slider->setRange(0, 100);
    brightness_slider->setPageStep(10);
    brightness_slider->setCursor(Qt::PointingHandCursor);

    brightness_value = TrapShackUi::MakeLabel("100%", "Value", card);
    brightness_value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    brightness_value->setMinimumWidth(42);

    brightness_row->addWidget(brightness_label);
    brightness_row->addWidget(brightness_slider, 1);
    brightness_row->addWidget(brightness_value);
    side->addLayout(brightness_row);

    connect(brightness_slider, &QSlider::valueChanged, this, &TrapShackLightingPage::onBrightnessChanged);

    color_layout->addLayout(side, 1);
    outer->addLayout(color_layout);

    return(card);
}

QWidget* TrapShackLightingPage::BuildEffectGroup(int group, const QString& title, const QString& note)
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 20, 24, 24);
    layout->setSpacing(16);

    QHBoxLayout* title_row = new QHBoxLayout();
    title_row->addWidget(TrapShackUi::MakeLabel(title, "GroupTitle", card));
    title_row->addStretch(1);
    title_row->addWidget(TrapShackUi::MakeLabel(note, "Hint", card), 0, Qt::AlignVCenter);
    layout->addLayout(title_row);

    EffectGroup entry;
    entry.container = new QWidget(card);
    entry.grid      = new QGridLayout(entry.container);
    entry.grid->setContentsMargins(0, 0, 0, 0);
    entry.grid->setSpacing(12);

    for(const TrapShackEffect& effect : TrapShackLighting::Effects())
    {
        if(effect.group != group)
        {
            continue;
        }

        TrapShackEffectTile* tile = new TrapShackEffectTile(effect.id, QString::fromStdString(effect.name), entry.container);

        tile->setAutoExclusive(false);
        tile->setToolTip(QString::fromStdString(effect.description));
        effect_buttons->addButton(tile);
        connect(tile, &QAbstractButton::clicked, this, &TrapShackLightingPage::onEffectClicked);

        effect_tiles.append(tile);
        entry.tiles.append(tile);
    }

    entry.container->installEventFilter(this);
    effect_groups.append(entry);
    RelayoutEffectGrid(effect_groups.size() - 1);

    layout->addWidget(entry.container);

    return(card);
}

QWidget* TrapShackLightingPage::BuildSpeedCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QHBoxLayout*    row     = new QHBoxLayout(card);

    row->setContentsMargins(24, 18, 24, 18);
    row->setSpacing(18);

    speed_label = TrapShackUi::MakeLabel("Speed", "CardTitle", card);
    speed_label->setMinimumWidth(92);

    speed_slider = new QSlider(Qt::Horizontal, card);
    speed_slider->setRange(0, 100);
    speed_slider->setPageStep(10);
    speed_slider->setCursor(Qt::PointingHandCursor);

    speed_value = TrapShackUi::MakeLabel("50%", "Value", card);
    speed_value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    speed_value->setMinimumWidth(42);

    row->addWidget(speed_label);
    row->addWidget(speed_slider, 1);
    row->addWidget(speed_value);

    connect(speed_slider, &QSlider::valueChanged, this, &TrapShackLightingPage::onSpeedChanged);

    return(card);
}

QWidget* TrapShackLightingPage::BuildDevicesCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 22, 24, 24);
    layout->setSpacing(14);

    QHBoxLayout* title_row = new QHBoxLayout();

    devices_hint = TrapShackUi::MakeLabel("", "Hint", card);

    title_row->addWidget(TrapShackUi::MakeCardHeading("Applies to", card));
    title_row->addStretch(1);
    title_row->addWidget(devices_hint);
    layout->addLayout(title_row);

    detection_bar = new QProgressBar(card);
    detection_bar->setRange(0, 100);
    detection_bar->setFixedHeight(6);
    detection_bar->setTextVisible(false);
    detection_bar->setVisible(false);
    layout->addWidget(detection_bar);

    chips_container = new QWidget(card);
    chips_layout    = new TrapShackFlowLayout(chips_container, 8, 8);
    layout->addWidget(chips_container);

    empty_label = TrapShackUi::MakeLabel(
        "USB devices show up on their own. Motherboard and RAM lighting needs the background service, "
        "you can turn it on in Settings.", "CardText", card);
    empty_label->setWordWrap(true);
    empty_label->setVisible(false);
    layout->addWidget(empty_label);

    return(card);
}

/*---------------------------------------------------------*\
| Narrow windows: stack the colour card above the rest      |
\*---------------------------------------------------------*/
void TrapShackLightingPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);

    /*-----------------------------------------------------*\
    | Narrow windows: quick picks drop below the picker     |
    \*-----------------------------------------------------*/
    if(color_layout != nullptr)
    {
        QBoxLayout::Direction direction = (width() < 760) ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;

        if(color_layout->direction() != direction)
        {
            color_layout->setDirection(direction);
        }
    }
}

/*---------------------------------------------------------*\
| Responsive effect grids: 4, 3 or 2 columns                |
\*---------------------------------------------------------*/
bool TrapShackLightingPage::eventFilter(QObject* watched, QEvent* event)
{
    if(event->type() == QEvent::Resize)
    {
        for(int index = 0; index < effect_groups.size(); index++)
        {
            if(effect_groups[index].container == watched)
            {
                RelayoutEffectGrid(index);
            }
        }
    }

    return(QWidget::eventFilter(watched, event));
}

void TrapShackLightingPage::RelayoutEffectGrid(int group_index)
{
    if((group_index < 0) || (group_index >= effect_groups.size()))
    {
        return;
    }

    EffectGroup& entry = effect_groups[group_index];

    int width   = entry.container->width();
    int columns = 2;

    if(width >= (4 * 120 + 3 * 12))
    {
        columns = 4;
    }
    else if(width >= (3 * 120 + 2 * 12))
    {
        columns = 3;
    }

    if(columns == entry.columns)
    {
        return;
    }

    entry.columns = columns;

    for(TrapShackEffectTile* tile : entry.tiles)
    {
        entry.grid->removeWidget(tile);
    }

    for(int index = 0; index < entry.tiles.size(); index++)
    {
        entry.grid->addWidget(entry.tiles[index], index / columns, index % columns);
    }

    for(int column = 0; column < 4; column++)
    {
        entry.grid->setColumnStretch(column, (column < columns) ? 1 : 0);
    }
}

/*---------------------------------------------------------*\
| Devices                                                   |
\*---------------------------------------------------------*/
void TrapShackLightingPage::RebuildDeviceChips()
{
    QLayoutItem* item;

    while((item = chips_layout->takeAt(0)) != nullptr)
    {
        if(item->widget() != nullptr)
        {
            delete item->widget();
        }

        delete item;
    }

    std::vector<RGBController*> controllers = window->Controllers();
    int                         included    = 0;

    for(RGBController* controller : controllers)
    {
        QString         key     = QString::fromStdString(TrapShackLighting::ControllerKey(controller));
        QString         name    = TrapShackNames::Name(controller);
        QPushButton*    chip    = new QPushButton(chips_container);
        QFontMetrics    metrics(chip->font());

        chip->setText(metrics.elidedText(name, Qt::ElideRight, 320));
        chip->setToolTip(QString("%1\n%2").arg(name, QString::fromStdString(controller->GetVendor())));
        chip->setCheckable(true);
        chip->setProperty("device_key", key);
        chip->setChecked(!excluded_devices.contains(key));
        chip->setCursor(Qt::PointingHandCursor);
        TrapShackUi::SetVariant(chip, "chip");

        if(chip->isChecked())
        {
            included++;
        }

        connect(chip, &QPushButton::toggled, this, [this, key](bool checked)
        {
            if(checked)
            {
                excluded_devices.remove(key);
                own_looks.remove(key);
            }
            else
            {
                excluded_devices.insert(key);
            }

            SaveState();
            UpdateSupportNotes();
            PushSyncConfig(true);
            emit TargetsChanged();

            /*---------------------------------------------*\
            | A device added back gets the current look     |
            \*---------------------------------------------*/
            if(checked)
            {
                for(RGBController* controller : window->Controllers())
                {
                    if(QString::fromStdString(TrapShackLighting::ControllerKey(controller)) == key)
                    {
                        ApplyToController(controller, TrapShackLighting::APPLY_FINAL);
                    }
                }

                window->ScheduleBootSave();
            }

            if(!window->IsDetecting())
            {
                onDetectionStateChanged(false, 100, QString());
            }
        });

        chips_layout->addWidget(chip);
    }

    empty_label->setVisible(controllers.empty() && !window->IsDetecting());
    chips_container->updateGeometry();

    if(!window->IsDetecting())
    {
        if(controllers.empty())
        {
            devices_hint->setText("No RGB devices found yet");
        }
        else
        {
            devices_hint->setText(QString("%1 of %2 devices").arg(included).arg(controllers.size()));
        }
    }
}

void TrapShackLightingPage::UpdateSupportNotes()
{
    std::vector<RGBController*> included;

    for(RGBController* controller : window->Controllers())
    {
        if(!excluded_devices.contains(QString::fromStdString(TrapShackLighting::ControllerKey(controller))))
        {
            included.push_back(controller);
        }
    }

    /*-----------------------------------------------------*\
    | A note only when a device can't show the real thing   |
    | (it has the effect neither built in nor drawn by us)  |
    \*-----------------------------------------------------*/
    TrapShackSync::Config config = CurrentSyncConfig();

    for(TrapShackEffectTile* tile : effect_tiles)
    {
        int effect_id   = tile->EffectId();
        int closest     = 0;

        config.state.effect = effect_id;

        if((effect_id != EFFECT_STATIC) && (effect_id != EFFECT_OFF))
        {
            for(RGBController* controller : included)
            {
                if(!TrapShackSync::IsNative(controller, effect_id) && !(window->EngineAvailable() && TrapShackSync::Drives(controller, config)))
                {
                    closest++;
                }
            }
        }

        if(closest == 0)
        {
            tile->SetSupportNote(QString());
        }
        else
        {
            tile->SetSupportNote(QString("Closest match on %1 device%2").arg(closest).arg(closest == 1 ? QString() : QString("s")));
        }
    }
}

void TrapShackLightingPage::onDevicesChanged()
{
    RebuildDeviceChips();
    UpdateSupportNotes();

    UpdateHero();
}

void TrapShackLightingPage::onDetectionStateChanged(bool running, int percent, QString text)
{
    detection_bar->setVisible(running);

    if(running)
    {
        detection_bar->setValue(percent);
        devices_hint->setText(text.isEmpty() ? QString("Looking for devices…") : QString("Looking for devices: %1").arg(text));
        empty_label->setVisible(false);
    }
    else
    {
        std::vector<RGBController*> controllers = window->Controllers();
        int                         included    = 0;

        for(RGBController* controller : controllers)
        {
            if(!excluded_devices.contains(QString::fromStdString(TrapShackLighting::ControllerKey(controller))))
            {
                included++;
            }
        }

        devices_hint->setText(controllers.empty() ? QString("No RGB devices found yet")
                                                  : QString("%1 of %2 devices").arg(included).arg(controllers.size()));
        empty_label->setVisible(controllers.empty());
    }
}

void TrapShackLightingPage::onBootLightingSaved()
{
    saved_label->setText(QString("<span style=\"color:%1; font-weight:700;\">&#10003;</span>&nbsp; Saved for next startup")
                         .arg(TrapShackTheme::Get()->Accent().name()));
}

/*---------------------------------------------------------*\
| Colour                                                    |
\*---------------------------------------------------------*/
void TrapShackLightingPage::SetColor(const QColor& color, bool from_wheel)
{
    QColor rgb = color.toRgb();

    state.color = ToRGB(rgb);

    hex_edit->setText(rgb.name().toUpper());
    current_swatch->SetSwatchColor(rgb);

    for(TrapShackEffectTile* tile : effect_tiles)
    {
        tile->SetPreviewColor(rgb);
    }

    for(TrapShackSwatch* swatch : swatches)
    {
        swatch->setChecked(swatch->SwatchColor().rgb() == rgb.rgb());
    }

    if(!from_wheel)
    {
        wheel->blockSignals(true);
        wheel->setColor(rgb);
        wheel->blockSignals(false);
    }

    UpdateHero();
}

void TrapShackLightingPage::onWheelColorChanged(const QColor& color)
{
    SetColor(color, true);

    /*-----------------------------------------------------*\
    | Picking a colour while a rainbow effect is on means   |
    | "I want this colour", so switch back to Static        |
    \*-----------------------------------------------------*/
    if(!TrapShackLighting::Effect(state.effect).uses_color)
    {
        SelectEffect(EFFECT_STATIC);
    }

    QueueApply(false);
}

void TrapShackLightingPage::onHexEdited()
{
    QString text = hex_edit->text().trimmed();

    if(!text.startsWith('#'))
    {
        text.prepend('#');
    }

    QColor color(text);

    if(!color.isValid() || (text.length() != 7))
    {
        hex_edit->setText(ToQColor(state.color).name().toUpper());
        return;
    }

    if(ToRGB(color) == state.color)
    {
        hex_edit->setText(color.name().toUpper());
        return;
    }

    SetColor(color, false);

    if(!TrapShackLighting::Effect(state.effect).uses_color)
    {
        SelectEffect(EFFECT_STATIC);
    }

    QueueApply(true);
}

void TrapShackLightingPage::onSwatchClicked()
{
    TrapShackSwatch* swatch = qobject_cast<TrapShackSwatch*>(sender());

    if(swatch == nullptr)
    {
        return;
    }

    ApplyQuickColor(swatch->SwatchColor());
}

void TrapShackLightingPage::ApplyQuickColor(const QColor& color)
{
    SetColor(color, false);

    if(!TrapShackLighting::Effect(state.effect).uses_color)
    {
        SelectEffect(EFFECT_STATIC);
    }

    QueueApply(true);
}

/*---------------------------------------------------------*\
| Effect / adjust                                           |
\*---------------------------------------------------------*/
void TrapShackLightingPage::SelectEffect(int effect_id)
{
    if(effect_id != EFFECT_OFF)
    {
        last_on_effect = effect_id;
    }

    state.effect = effect_id;

    bool found = false;

    for(TrapShackEffectTile* tile : effect_tiles)
    {
        if(tile->EffectId() == effect_id)
        {
            tile->setChecked(true);
            found = true;
        }
    }

    /*-----------------------------------------------------*\
    | Off has no tile: clear the selection                  |
    \*-----------------------------------------------------*/
    if(!found && (effect_buttons != nullptr) && (effect_buttons->checkedButton() != nullptr))
    {
        effect_buttons->setExclusive(false);
        effect_buttons->checkedButton()->setChecked(false);
        effect_buttons->setExclusive(true);
    }

    UpdateAdjustAvailability();

    UpdateHero();
}

void TrapShackLightingPage::TogglePower()
{
    if(state.effect == EFFECT_OFF)
    {
        int restore = ((last_on_effect >= 0) && (last_on_effect < EFFECT_COUNT) && (last_on_effect != EFFECT_OFF)) ? last_on_effect : EFFECT_STATIC;

        ApplyEffectId(restore);
    }
    else
    {
        ApplyEffectId(EFFECT_OFF);
    }
}

void TrapShackLightingPage::onEffectClicked()
{
    TrapShackEffectTile* tile = qobject_cast<TrapShackEffectTile*>(sender());

    if(tile != nullptr)
    {
        ApplyEffectId(tile->EffectId());
    }
}

void TrapShackLightingPage::ApplyEffectId(int effect_id)
{
    SelectEffect(effect_id);
    QueueApply(true);
}

void TrapShackLightingPage::UpdateAdjustAvailability()
{
    const TrapShackEffect& effect = TrapShackLighting::Effect(state.effect);

    speed_slider->setEnabled(effect.uses_speed);
    speed_label->setEnabled(effect.uses_speed);
    speed_value->setEnabled(effect.uses_speed);

    bool brightness_enabled = (state.effect != EFFECT_OFF);

    brightness_slider->setEnabled(brightness_enabled);
    brightness_value->setEnabled(brightness_enabled);
}

void TrapShackLightingPage::onBrightnessChanged(int value)
{
    state.brightness = value;
    brightness_value->setText(QString("%1%").arg(value));
    QueueApply(false);

    UpdateHero();
}

void TrapShackLightingPage::onSpeedChanged(int value)
{
    state.speed = value;
    speed_value->setText(QString("%1%").arg(value));
    QueueApply(false);

    UpdateHero();
}

/*---------------------------------------------------------*\
| Applying                                                  |
\*---------------------------------------------------------*/
void TrapShackLightingPage::QueueApply(bool immediate)
{
    if(immediate)
    {
        live_timer.stop();
        final_timer.start(0);
    }
    else
    {
        if(!live_timer.isActive())
        {
            live_timer.start();
        }

        final_timer.start(380);
    }
}

void TrapShackLightingPage::onLiveTimer()
{
    ApplyNow(TrapShackLighting::APPLY_LIVE);
}

void TrapShackLightingPage::onFinalTimer()
{
    live_timer.stop();

    ApplyNow(TrapShackLighting::APPLY_FINAL);
    SaveState();

    window->ScheduleBootSave();
}

void TrapShackLightingPage::ApplyNow(TrapShackLighting::ApplyPhase phase)
{
    StopFinding();

    /*-----------------------------------------------------*\
    | Tell the sync engine first: when sync stops, it must  |
    | let go of the devices before they get their hardware  |
    | effect, or its last frame could land on top           |
    \*-----------------------------------------------------*/
    PushSyncConfig(phase == TrapShackLighting::APPLY_FINAL);

    for(RGBController* controller : window->Controllers())
    {
        const QString key = QString::fromStdString(TrapShackLighting::ControllerKey(controller));

        if(excluded_devices.contains(key))
        {
            LightOwn(controller, key);
            continue;
        }

        ApplyToController(controller, phase);
    }
}

void TrapShackLightingPage::ApplyToController(RGBController* controller, TrapShackLighting::ApplyPhase phase)
{
    /*-----------------------------------------------------*\
    | Devices the engine draws (synced, scenes, or effects  |
    | the device lacks) are left to it                      |
    \*-----------------------------------------------------*/
    if(window->EngineAvailable() && TrapShackSync::Drives(controller, CurrentSyncConfig()))
    {
        return;
    }

    TrapShackLighting::Apply(controller, state, phase);
}

TrapShackSync::Config TrapShackLightingPage::CurrentSyncConfig() const
{
    TrapShackSync::Config config;

    config.enabled = sync_enabled;
    config.fill_in = fill_in_enabled;
    config.state   = state;

    for(const QString& key : excluded_devices)
    {
        config.excluded.push_back(key.toStdString());
    }

    /* The engine leaves a device alone while it blinks */
    if(found != nullptr)
    {
        config.excluded.push_back(found_key);
    }

    return(config);
}

void TrapShackLightingPage::PushSyncConfig(bool save)
{
    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();

    if(settings == nullptr)
    {
        return;
    }

    settings->SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(CurrentSyncConfig()));

    if(save)
    {
        settings->SaveSettings();
    }
}

void TrapShackLightingPage::SetFillInEnabled(bool enabled)
{
    if(enabled == fill_in_enabled)
    {
        return;
    }

    fill_in_enabled = enabled;
    SaveState();

    ApplyNow(TrapShackLighting::APPLY_FINAL);
    UpdateSupportNotes();
    window->ScheduleBootSave();
}

void TrapShackLightingPage::SetSyncEnabled(bool enabled)
{
    if(enabled == sync_enabled)
    {
        return;
    }

    sync_enabled = enabled;
    SaveState();

    /*-----------------------------------------------------*\
    | Re-apply so devices move between the engine and their |
    | hardware effects                                      |
    \*-----------------------------------------------------*/
    ApplyNow(TrapShackLighting::APPLY_FINAL);
    window->ScheduleBootSave();

    UpdateHero();
}

QVariantMap TrapShackLightingPage::ExportLook() const
{
    QVariantMap look;
    look["effect"]      = QString::fromStdString(TrapShackLighting::Effect(state.effect).key);
    look["color"]       = ToQColor(state.color).name();
    look["brightness"]  = state.brightness;
    look["speed"]       = state.speed;
    look["reverse"]     = state.reverse;
    look["second"]      = state.two_colors ? SecondColor().name() : QString();
    look["sync"]        = sync_enabled;
    look["excluded"]    = QStringList(excluded_devices.begin(), excluded_devices.end());
    if(!own_looks.isEmpty())
    {
        look["own_looks"] = own_looks;
    }
    return(look);
}

bool TrapShackLightingPage::LookIsSynced(const QVariantMap& look) const
{
    /*-----------------------------------------------------*\
    | Any moving look may need the engine (sync, scenes or  |
    | effects a device lacks)                               |
    \*-----------------------------------------------------*/
    int effect = TrapShackLighting::EffectFromKey(look.value("effect").toString().toStdString());
    return(TrapShackSync::IsAnimated(effect));
}

/*---------------------------------------------------------*\
| Whether the lights were changed since this look. What the |
| effect doesn't use makes no difference, nor does turning  |
| the lights off: the look comes back with them             |
\*---------------------------------------------------------*/
bool TrapShackLightingPage::LookDiffers(const QVariantMap& look) const
{
    if(state.effect == EFFECT_OFF)
    {
        return(false);
    }

    const TrapShackEffect& effect = TrapShackLighting::Effect(state.effect);
    const QVariantMap      now    = ExportLook();

    /* A look saved before there was a second color has none */
    if(TrapShackLighting::TakesSecond(state.effect) && (look.value("second").toString() != now.value("second").toString()))
    {
        return(true);
    }

    for(auto entry = look.constBegin(); entry != look.constEnd(); ++entry)
    {
        if(!now.contains(entry.key()) || (entry.key() == "second") || (entry.key() == "color" && !effect.uses_color) || (entry.key() == "speed" && !effect.uses_speed)
           || (entry.key() == "reverse" && !TrapShackLighting::HasDirection(state.effect)) || (entry.key() == "sync" && !TrapShackSync::IsAnimated(state.effect)))
        {
            continue;
        }

        if(entry.key() == "excluded")
        {
            const QStringList excluded = entry.value().toStringList();
            if(QSet<QString>(excluded.begin(), excluded.end()) != excluded_devices)
            {
                return(true);
            }
        }
        else if(entry.value().toString() != now.value(entry.key()).toString())
        {
            return(true);
        }
    }

    return(false);
}

void TrapShackLightingPage::RestoreLook(const QVariantMap& look)
{
    QColor color(look.value("color").toString());
    QColor second(look.value("second").toString());

    state.effect     = TrapShackLighting::EffectFromKey(look.value("effect").toString().toStdString());
    state.brightness = qBound(0, look.value("brightness", 100).toInt(), 100);
    state.speed      = qBound(0, look.value("speed", 50).toInt(), 100);
    state.reverse    = look.value("reverse", false).toBool();
    state.two_colors = second.isValid();
    if(second.isValid())
    {
        state.second = ToRGB(second);
    }
    sync_enabled     = look.value("sync", sync_enabled).toBool();

    /* A device painted on its own when the look was saved is on its own again */
    if(look.contains("excluded"))
    {
        const QStringList excluded = look.value("excluded").toStringList();
        excluded_devices = QSet<QString>(excluded.begin(), excluded.end());
        own_looks        = look.value("own_looks").toMap();
        RebuildDeviceChips();
        UpdateSupportNotes();
        emit TargetsChanged();
    }

    SelectEffect(state.effect);
    if(color.isValid())
    {
        SetColor(color, false);
    }

    brightness_slider->blockSignals(true);
    speed_slider->blockSignals(true);
    brightness_slider->setValue(state.brightness);
    speed_slider->setValue(state.speed);
    brightness_value->setText(QString("%1%").arg(state.brightness));
    speed_value->setText(QString("%1%").arg(state.speed));
    brightness_slider->blockSignals(false);
    speed_slider->blockSignals(false);

    SaveState();

    /*-----------------------------------------------------*\
    | The profile already set the hardware; only the sync   |
    | engine needs telling                                  |
    \*-----------------------------------------------------*/
    PushSyncConfig(true);
}

/*---------------------------------------------------------*\
| One-click looks (Profiles page presets)                   |
\*---------------------------------------------------------*/
void TrapShackLightingPage::ApplyLook(const QVariantMap& look)
{
    RestoreLook(look);
    ApplyNow(TrapShackLighting::APPLY_FINAL);
    window->ScheduleBootSave();
}

/* A slider or color still on its way to the devices must not land on top of a profile */
void TrapShackLightingPage::DropPending()
{
    live_timer.stop();
    final_timer.stop();
    StopFinding();
}

void TrapShackLightingPage::ReleaseSync()
{
    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();

    if(settings == nullptr)
    {
        return;
    }

    StopFinding();

    /*-----------------------------------------------------*\
    | A still effect makes the engine let go of everything  |
    \*-----------------------------------------------------*/
    TrapShackSync::Config config = CurrentSyncConfig();
    config.enabled      = false;
    config.state.effect = EFFECT_STATIC;

    settings->SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(config));
    settings->SaveSettings();
}

void TrapShackLightingPage::ApplyStaticToAll(const QColor& color)
{
    SelectEffect(EFFECT_STATIC);
    state.effect     = EFFECT_STATIC;
    state.brightness = 100;
    brightness_slider->setValue(100);
    SetColor(color, false);
    QueueApply(true);
}

/*---------------------------------------------------------*\
| Persistence                                               |
\*---------------------------------------------------------*/
void TrapShackLightingPage::LoadState()
{
    QSettings* settings = TrapShackTheme::Settings();

    QColor color(settings->value("lighting/color", "#FF0000").toString());

    state.effect        = TrapShackLighting::EffectFromKey(settings->value("lighting/effect", "static").toString().toStdString());
    state.color         = ToRGB(color.isValid() ? color : TrapShackTheme::DefaultAccent());
    state.brightness    = qBound(0, settings->value("lighting/brightness", 100).toInt(), 100);
    state.speed         = qBound(0, settings->value("lighting/speed", 50).toInt(), 100);

    state.reverse       = settings->value("lighting/reverse", false).toBool();
    state.two_colors    = settings->value("lighting/two_colors", false).toBool();

    const QColor second(settings->value("lighting/second").toString());
    if(second.isValid())
    {
        state.second = ToRGB(second);
    }

    sync_enabled        = settings->value("lighting/sync", false).toBool();
    fill_in_enabled     = settings->value("lighting/fill_in", true).toBool();
    last_on_effect      = TrapShackLighting::EffectFromKey(settings->value("lighting/last_effect", "static").toString().toStdString());

    const QStringList excluded = settings->value("lighting/excluded").toStringList();

    excluded_devices.clear();

    for(const QString& key : excluded)
    {
        excluded_devices.insert(key);
    }

    own_looks = settings->value("lighting/own_looks").toMap();

    /* The app's own settings are gone or new: the engine still knows what the lights are doing */
    SettingsManager* engine = ResourceManager::get()->GetSettingsManager();
    if(!settings->contains("lighting/effect") && engine != nullptr)
    {
        const nlohmann::json playing = engine->GetSettings(TrapShackSync::SETTINGS_KEY);
        if(playing.is_object() && playing.contains("effect"))
        {
            const TrapShackSync::Config config = TrapShackSync::ConfigFromJson(playing);
            state           = config.state;
            sync_enabled    = config.enabled;
            fill_in_enabled = config.fill_in;
            for(const std::string& key : config.excluded) excluded_devices.insert(QString::fromStdString(key));
            if(state.effect != EFFECT_OFF) last_on_effect = state.effect;
        }
    }

    NoteLook();
}

void TrapShackLightingPage::RefreshRecent()
{
    if(recent_layout == nullptr)
    {
        return;
    }

    while(QLayoutItem* item = recent_layout->takeAt(0))
    {
        if(item->widget() != nullptr) item->widget()->deleteLater();
        delete item;
    }

    QStringList recent = TrapShackTheme::Settings()->value("lighting/recent").toStringList();

    recent_layout->addWidget(TrapShackUi::MakeLabel("Recent", "Hint", recent_host));
    recent_layout->addSpacing(4);

    for(const QString& name : recent)
    {
        QColor color(name);
        if(!color.isValid()) continue;

        TrapShackSwatch* swatch = new TrapShackSwatch(color, color.name().toUpper(), 26, recent_host);
        connect(swatch, &QAbstractButton::clicked, this, &TrapShackLightingPage::onSwatchClicked);
        recent_layout->addWidget(swatch);
    }

    recent_layout->addStretch(1);
    recent_host->setVisible(!recent.isEmpty());
}

void TrapShackLightingPage::SaveState()
{
    QSettings*  settings = TrapShackTheme::Settings();

    /*-----------------------------------------------------*\
    | Remember colours that aren't quick picks (newest      |
    | first, eight at most)                                 |
    \*-----------------------------------------------------*/
    QList<QColor> used = { ToQColor(state.color) };
    if(state.two_colors)
    {
        used.prepend(SecondColor());
    }

    for(const QColor& color : used)
    {
        bool    is_quick  = false;

        for(const QuickPick& pick : quick_picks)
        {
            if(pick.color.rgb() == color.rgb()) { is_quick = true; break; }
        }

        QStringList recent = settings->value("lighting/recent").toStringList();
        QString     name   = color.name().toUpper();

        /* Not mid-drag on the picker: only colours you settle on */
        bool dragging = QGuiApplication::mouseButtons() != Qt::NoButton;

        if(!is_quick && !dragging && !recent.mid(0, used.size()).contains(name))
        {
            recent.removeAll(name);
            recent.prepend(name);
            while(recent.size() > 8) recent.removeLast();
            settings->setValue("lighting/recent", recent);
            RefreshRecent();
            emit LookChanged();
        }
    }
    QStringList excluded;

    for(const QString& key : excluded_devices)
    {
        excluded.append(key);
    }

    settings->setValue("lighting/effect",     QString::fromStdString(TrapShackLighting::Effect(state.effect).key));
    settings->setValue("lighting/color",      ToQColor(state.color).name());
    settings->setValue("lighting/brightness", state.brightness);
    settings->setValue("lighting/speed",      state.speed);
    settings->setValue("lighting/reverse",    state.reverse);
    settings->setValue("lighting/two_colors", state.two_colors);
    settings->setValue("lighting/second",     SecondColor().name());
    settings->setValue("lighting/excluded",   excluded);
    settings->setValue("lighting/own_looks",  own_looks);
    settings->setValue("lighting/sync",       sync_enabled);
    settings->setValue("lighting/fill_in",    fill_in_enabled);
    settings->setValue("lighting/last_effect", QString::fromStdString(TrapShackLighting::Effect(last_on_effect).key));
    settings->sync();

    NoteLook();
}

/*---------------------------------------------------------*\
| Undo                                                      |
\*---------------------------------------------------------*/
QVariantMap TrapShackLightingPage::MainLook() const
{
    QVariantMap look = ExportLook();
    look.remove("excluded");
    look.remove("own_looks");
    return(look);
}

void TrapShackLightingPage::NoteLook()
{
    const int MOST = 30;

    if(!IsOn())
    {
        return;
    }

    const QVariantMap now = MainLook();

    if(!noted.isEmpty() && (now != noted))
    {
        undo.append(noted);
        if(undo.size() > MOST)
        {
            undo.removeFirst();
        }
    }
    noted = now;
}

bool TrapShackLightingPage::CanUndo() const
{
    return(IsOn() && (!undo.isEmpty() || (!noted.isEmpty() && (MainLook() != noted))));
}

void TrapShackLightingPage::Undo()
{
    if(!CanUndo())
    {
        return;
    }

    /* A change still on its way to the devices is the one to take back */
    DropPending();
    if(MainLook() == noted)
    {
        noted = undo.takeLast();
    }

    ApplyLook(QVariantMap(noted));
    emit LookChanged();
}
