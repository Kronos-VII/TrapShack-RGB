/*---------------------------------------------------------*\
| TrapShackLightingPage.cpp                                 |
|                                                           |
|   One-click lighting page                                 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackLightingPage.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"
#include "TrapShackColorPicker.h"
#include "TrapShackSync.h"
#include "ResourceManager.h"
#include "SettingsManager.h"

#include <QEvent>
#include <QResizeEvent>
#include <QFontMetrics>
#include <QGridLayout>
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

static QColor ToQColor(RGBColor color)
{
    return(QColor(RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color)));
}

static RGBColor ToRGB(const QColor& color)
{
    QColor rgb = color.toRgb();

    return(ToRGBColor((unsigned int)rgb.red(), (unsigned int)rgb.green(), (unsigned int)rgb.blue()));
}

/*---------------------------------------------------------*\
| Construction                                              |
\*---------------------------------------------------------*/
TrapShackLightingPage::TrapShackLightingPage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;

    LoadState();

    QVBoxLayout* body   = TrapShackUi::MakeScrollPage(this);
    QHBoxLayout* header = TrapShackUi::MakePageHeader(body, "Lighting",
                            "Pick a colour and it goes to every device at once. It comes back by itself every time you start your PC.");

    saved_label = new QLabel(this);
    saved_label->setObjectName("Hint");
    saved_label->setTextFormat(Qt::RichText);
    header->addWidget(saved_label, 0, Qt::AlignBottom | Qt::AlignRight);

    /*-----------------------------------------------------*\
    | Live preview of the current look                      |
    \*-----------------------------------------------------*/
    hero = new TrapShackGlowPreview(this);
    body->addWidget(hero);
    body->addSpacing(4);

    /*-----------------------------------------------------*\
    | Two columns: colour on the left; current effect,      |
    | brightness and devices on the right. The effect grid  |
    | itself lives on the Effects page.                     |
    \*-----------------------------------------------------*/
    QHBoxLayout* columns = new QHBoxLayout();
    columns->setSpacing(20);
    columns_layout = columns;

    columns->addWidget(BuildColorCard(), 0, Qt::AlignTop);

    QVBoxLayout* right = new QVBoxLayout();
    right->setSpacing(20);
    right->addWidget(BuildCurrentEffectCard());
    right->addWidget(BuildBrightnessCard());
    right->addWidget(BuildDevicesCard());
    right->addStretch(1);

    columns->addLayout(right, 1);

    /*-----------------------------------------------------*\
    | Effects page content: built here so there is one      |
    | source of truth, shown by TrapShackEffectsPage        |
    \*-----------------------------------------------------*/
    effects_panel = new QWidget(this);
    effects_panel->setObjectName("EffectsPanel");

    QVBoxLayout* effects_layout = new QVBoxLayout(effects_panel);
    effects_layout->setContentsMargins(0, 0, 0, 0);
    effects_layout->setSpacing(20);

    effects_hero = new TrapShackGlowPreview(effects_panel);
    effects_layout->addWidget(effects_hero);
    effects_layout->addWidget(BuildEffectCard());
    effects_layout->addWidget(BuildSpeedCard());
    effects_layout->addStretch(1);
    effects_panel->hide();

    body->addLayout(columns);
    body->addStretch(1);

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
void TrapShackLightingPage::UpdateHero()
{
    if(hero == nullptr)
    {
        return;
    }

    QColor  color   = ToQColor(state.color);
    QString effect  = QString::fromStdString(TrapShackLighting::Effect(state.effect).name);
    QString color_name;

    for(const QuickPick& pick : quick_picks)
    {
        if(pick.color == color)
        {
            color_name = pick.name;
        }
    }

    if(color_name.isEmpty())
    {
        color_name = color.name().toUpper();
    }

    std::size_t count   = window->Controllers().size();
    QString     devices = (count == 0) ? QString("Looking for devices") : QString("%1 device%2").arg(count).arg(count == 1 ? QString() : QString("s"));

    QString title;
    if(state.effect == EFFECT_OFF)
    {
        title = "Lights off";
    }
    else if(TrapShackLighting::Effect(state.effect).uses_color)
    {
        title = QString("%1  ·  %2").arg(effect, color_name);
    }
    else
    {
        title = effect;
    }

    hero->SetTexts(title,
                   QString("%1  ·  Brightness %2%  ·  Restores by itself at startup").arg(devices).arg(state.brightness),
                   sync_enabled ? QString("SYNCED") : QString("LIVE"));
    hero->SetState(state.effect, color, state.brightness, state.speed);

    if(effects_hero != nullptr)
    {
        effects_hero->SetTexts(title, QString("Speed %1%  ·  Brightness %2%").arg(state.speed).arg(state.brightness), QString());
        effects_hero->SetState(state.effect, color, state.brightness, state.speed);
    }

    if(current_effect_label != nullptr)
    {
        const TrapShackEffect& current = TrapShackLighting::Effect(state.effect);

        current_effect_label->setText(effect);
        current_effect_note->setText(QString::fromStdString(current.description));
    }
}

/*---------------------------------------------------------*\
| Cards                                                     |
\*---------------------------------------------------------*/
QWidget* TrapShackLightingPage::BuildColorCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    card->setFixedWidth(316);
    layout->setContentsMargins(24, 22, 24, 24);
    layout->setSpacing(14);

    layout->addWidget(TrapShackUi::MakeSectionLabel("Colour", card));

    /*-----------------------------------------------------*\
    | Picker                                                |
    \*-----------------------------------------------------*/
    wheel = new TrapShackColorPicker(card);
    wheel->setFixedSize(268, 238);
    layout->addWidget(wheel, 0, Qt::AlignHCenter);

    connect(wheel, &TrapShackColorPicker::colorChanged, this, &TrapShackLightingPage::onWheelColorChanged);

    /*-----------------------------------------------------*\
    | Current colour + hex                                  |
    \*-----------------------------------------------------*/
    QHBoxLayout* hex_row = new QHBoxLayout();
    hex_row->setSpacing(10);

    current_swatch = new TrapShackSwatch(ToQColor(state.color), "Current colour", 28, card);
    current_swatch->setCheckable(false);
    current_swatch->setAttribute(Qt::WA_TransparentForMouseEvents);
    current_swatch->setCursor(Qt::ArrowCursor);

    hex_edit = new QLineEdit(card);
    hex_edit->setMaxLength(7);
    hex_edit->setPlaceholderText("#FF0000");
    hex_edit->setToolTip("Type a hex colour and press Enter");
    hex_edit->setValidator(new QRegularExpressionValidator(QRegularExpression("#?[0-9A-Fa-f]{0,6}"), hex_edit));

    connect(hex_edit, &QLineEdit::editingFinished, this, &TrapShackLightingPage::onHexEdited);

    hex_row->addWidget(current_swatch);
    hex_row->addWidget(hex_edit, 1);
    layout->addLayout(hex_row);

    layout->addWidget(TrapShackUi::MakeDivider(card));

    /*-----------------------------------------------------*\
    | Quick picks                                           |
    \*-----------------------------------------------------*/
    layout->addWidget(TrapShackUi::MakeSectionLabel("Quick picks", card));

    QGridLayout* grid = new QGridLayout();
    grid->setHorizontalSpacing(4);
    grid->setVerticalSpacing(6);

    int index = 0;

    for(const QuickPick& pick : quick_picks)
    {
        TrapShackSwatch* swatch = new TrapShackSwatch(pick.color, pick.name, 26, card);

        connect(swatch, &QAbstractButton::clicked, this, &TrapShackLightingPage::onSwatchClicked);

        grid->addWidget(swatch, index / 6, index % 6, Qt::AlignCenter);
        swatches.append(swatch);
        index++;
    }

    layout->addLayout(grid);

    return(card);
}

QWidget* TrapShackLightingPage::BuildEffectCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 22, 24, 24);
    layout->setSpacing(14);

    QHBoxLayout*    title_row   = new QHBoxLayout();
    QLabel*         note        = TrapShackUi::MakeLabel("Runs on the devices themselves wherever possible, so it costs your PC nothing", "Hint", card);

    note->setWordWrap(false);
    title_row->addWidget(TrapShackUi::MakeSectionLabel("Effect", card));
    title_row->addStretch(1);
    title_row->addWidget(note);
    layout->addLayout(title_row);

    effect_container = new QWidget(card);
    effect_grid      = new QGridLayout(effect_container);
    effect_grid->setContentsMargins(0, 0, 0, 0);
    effect_grid->setSpacing(12);

    for(const TrapShackEffect& effect : TrapShackLighting::Effects())
    {
        TrapShackEffectTile* tile = new TrapShackEffectTile(effect.id, QString::fromStdString(effect.name), effect_container);

        tile->setToolTip(QString::fromStdString(effect.description));
        connect(tile, &QAbstractButton::clicked, this, &TrapShackLightingPage::onEffectClicked);

        effect_tiles.append(tile);
    }

    effect_container->installEventFilter(this);
    RelayoutEffectGrid();

    layout->addWidget(effect_container);

    return(card);
}

QWidget* TrapShackLightingPage::BuildCurrentEffectCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QHBoxLayout*    layout  = new QHBoxLayout(card);
    QVBoxLayout*    text    = new QVBoxLayout();

    layout->setContentsMargins(24, 18, 20, 18);
    layout->setSpacing(16);
    text->setSpacing(4);

    text->addWidget(TrapShackUi::MakeSectionLabel("Effect", card));

    current_effect_label = TrapShackUi::MakeLabel("", "CardTitle", card);
    current_effect_note  = TrapShackUi::MakeLabel("", "Hint", card);
    current_effect_note->setWordWrap(true);

    text->addWidget(current_effect_label);
    text->addWidget(current_effect_note);

    QPushButton* change = new QPushButton("Change effect", card);
    change->setCursor(Qt::PointingHandCursor);
    connect(change, &QPushButton::clicked, this, [this]() { window->NavigateTo(TrapShackWindow::PAGE_EFFECTS); });

    layout->addLayout(text, 1);
    layout->addWidget(change, 0, Qt::AlignVCenter);

    return(card);
}

QWidget* TrapShackLightingPage::BuildBrightnessCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QHBoxLayout*    row     = new QHBoxLayout(card);

    row->setContentsMargins(24, 18, 24, 18);
    row->setSpacing(18);

    QLabel* brightness_label = TrapShackUi::MakeLabel("Brightness", "CardTitle", card);
    brightness_label->setMinimumWidth(92);

    brightness_slider = new QSlider(Qt::Horizontal, card);
    brightness_slider->setRange(0, 100);
    brightness_slider->setPageStep(10);
    brightness_slider->setCursor(Qt::PointingHandCursor);

    brightness_value = TrapShackUi::MakeLabel("100%", "Value", card);
    brightness_value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    brightness_value->setMinimumWidth(42);

    row->addWidget(brightness_label);
    row->addWidget(brightness_slider, 1);
    row->addWidget(brightness_value);

    connect(brightness_slider, &QSlider::valueChanged, this, &TrapShackLightingPage::onBrightnessChanged);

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

    title_row->addWidget(TrapShackUi::MakeSectionLabel("Applies to", card));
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

    if(columns_layout != nullptr)
    {
        QBoxLayout::Direction direction = (width() < 800) ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;

        if(columns_layout->direction() != direction)
        {
            columns_layout->setDirection(direction);
        }
    }
}

/*---------------------------------------------------------*\
| Responsive effect grid: 4, 3 or 2 columns                 |
\*---------------------------------------------------------*/
bool TrapShackLightingPage::eventFilter(QObject* watched, QEvent* event)
{
    if((watched == effect_container) && (event->type() == QEvent::Resize))
    {
        RelayoutEffectGrid();
    }

    return(QWidget::eventFilter(watched, event));
}

void TrapShackLightingPage::RelayoutEffectGrid()
{
    if(effect_grid == nullptr)
    {
        return;
    }

    int width   = effect_container->width();
    int columns = 2;

    if(width >= (4 * 118 + 3 * 12))
    {
        columns = 4;
    }
    else if(width >= (3 * 118 + 2 * 12))
    {
        columns = 3;
    }

    if(columns == effect_columns)
    {
        return;
    }

    effect_columns = columns;

    for(TrapShackEffectTile* tile : effect_tiles)
    {
        effect_grid->removeWidget(tile);
    }

    for(int index = 0; index < effect_tiles.size(); index++)
    {
        effect_grid->addWidget(effect_tiles[index], index / columns, index % columns);
    }

    for(int column = 0; column < 4; column++)
    {
        effect_grid->setColumnStretch(column, (column < columns) ? 1 : 0);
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
        QString         name    = QString::fromStdString(controller->GetDisplayName());
        QPushButton*    chip    = new QPushButton(chips_container);
        QFontMetrics    metrics(chip->font());

        chip->setText(metrics.elidedText(name, Qt::ElideRight, 220));
        chip->setToolTip(QString("%1\n%2").arg(name, QString::fromStdString(controller->GetVendor())));
        chip->setCheckable(true);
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
            }
            else
            {
                excluded_devices.insert(key);
            }

            SaveState();
            UpdateSupportNotes();
            PushSyncConfig(true);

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

    int total = (int)included.size();

    for(TrapShackEffectTile* tile : effect_tiles)
    {
        if(total == 0)
        {
            tile->SetSupportNote(QString());
            continue;
        }

        int effect_id   = tile->EffectId();
        int native      = ((effect_id == EFFECT_STATIC) || (effect_id == EFFECT_OFF)) ? total : TrapShackLighting::NativeSupportCount(included, effect_id);

        if(native == total)
        {
            tile->SetSupportNote(QString());
        }
        else if(native == 0)
        {
            tile->SetSupportNote("Closest match used");
        }
        else
        {
            tile->SetSupportNote(QString("%1 of %2 devices").arg(native).arg(total));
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
        devices_hint->setText(text.isEmpty() ? QString("Looking for devices...") : QString("Looking for devices: %1").arg(text));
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
    state.effect = effect_id;

    for(TrapShackEffectTile* tile : effect_tiles)
    {
        if(tile->EffectId() == effect_id)
        {
            tile->setChecked(true);
        }
    }

    UpdateAdjustAvailability();

    UpdateHero();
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
    /*-----------------------------------------------------*\
    | Tell the sync engine first: when sync stops, it must  |
    | let go of the devices before they get their hardware  |
    | effect, or its last frame could land on top           |
    \*-----------------------------------------------------*/
    PushSyncConfig(phase == TrapShackLighting::APPLY_FINAL);

    for(RGBController* controller : window->Controllers())
    {
        if(excluded_devices.contains(QString::fromStdString(TrapShackLighting::ControllerKey(controller))))
        {
            continue;
        }

        ApplyToController(controller, phase);
    }
}

void TrapShackLightingPage::ApplyToController(RGBController* controller, TrapShackLighting::ApplyPhase phase)
{
    /*-----------------------------------------------------*\
    | While syncing, the engine draws these devices itself  |
    \*-----------------------------------------------------*/
    if(sync_enabled && TrapShackSync::IsAnimated(state.effect) && TrapShackSync::Handles(controller))
    {
        return;
    }

    TrapShackLighting::Apply(controller, state, phase);
}

void TrapShackLightingPage::PushSyncConfig(bool save)
{
    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();

    if(settings == nullptr)
    {
        return;
    }

    TrapShackSync::Config config;
    config.enabled = sync_enabled;
    config.state   = state;

    for(const QString& key : excluded_devices)
    {
        config.excluded.push_back(key.toStdString());
    }

    settings->SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(config));

    if(save)
    {
        settings->SaveSettings();
    }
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
    look["sync"]        = sync_enabled;
    return(look);
}

bool TrapShackLightingPage::LookIsSynced(const QVariantMap& look) const
{
    int effect = TrapShackLighting::EffectFromKey(look.value("effect").toString().toStdString());
    return(look.value("sync").toBool() && TrapShackSync::IsAnimated(effect));
}

void TrapShackLightingPage::RestoreLook(const QVariantMap& look)
{
    QColor color(look.value("color").toString());

    state.effect     = TrapShackLighting::EffectFromKey(look.value("effect").toString().toStdString());
    state.brightness = qBound(0, look.value("brightness", 100).toInt(), 100);
    state.speed      = qBound(0, look.value("speed", 50).toInt(), 100);
    sync_enabled     = look.value("sync", sync_enabled).toBool();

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

void TrapShackLightingPage::ReleaseSync()
{
    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();

    if(settings == nullptr)
    {
        return;
    }

    TrapShackSync::Config config;
    config.enabled = false;
    config.state   = state;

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

    sync_enabled        = settings->value("lighting/sync", false).toBool();

    const QStringList excluded = settings->value("lighting/excluded").toStringList();

    excluded_devices.clear();

    for(const QString& key : excluded)
    {
        excluded_devices.insert(key);
    }
}

void TrapShackLightingPage::SaveState()
{
    QSettings*  settings = TrapShackTheme::Settings();
    QStringList excluded;

    for(const QString& key : excluded_devices)
    {
        excluded.append(key);
    }

    settings->setValue("lighting/effect",     QString::fromStdString(TrapShackLighting::Effect(state.effect).key));
    settings->setValue("lighting/color",      ToQColor(state.color).name());
    settings->setValue("lighting/brightness", state.brightness);
    settings->setValue("lighting/speed",      state.speed);
    settings->setValue("lighting/excluded",   excluded);
    settings->setValue("lighting/sync",       sync_enabled);
    settings->sync();
}
