/*---------------------------------------------------------*\
| TrapShackDeviceView.cpp                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackDeviceView.h"
#include <QVariantMap>
#include "TrapShackTheme.h"
#include <QPainter>
#include "TrapShackColorPicker.h"
#include "TrapShackWidgets.h"
#include "ProfileManager.h"
#include "ResourceManager.h"
#include "RGBController.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

/*---------------------------------------------------------*\
| Same LED-true colours as the Lighting page                |
\*---------------------------------------------------------*/
namespace
{
    struct Pick
    {
        const char* name;
        QColor      color;
    };

    const Pick PICKS[] =
    {
        { "Red",     QColor(0xFF, 0x00, 0x00) },
        { "Orange",  QColor(0xFF, 0x40, 0x00) },
        { "Yellow",  QColor(0xFF, 0xC0, 0x00) },
        { "Green",   QColor(0x00, 0xFF, 0x00) },
        { "Cyan",    QColor(0x00, 0xFF, 0xFF) },
        { "Blue",    QColor(0x00, 0x00, 0xFF) },
        { "Purple",  QColor(0x80, 0x00, 0xFF) },
        { "Magenta", QColor(0xFF, 0x00, 0xFF) },
        { "Pink",    QColor(0xFF, 0x00, 0x60) },
        { "White",   QColor(0xFF, 0xFF, 0xFF) },
    };

    QColor ToQColor(RGBColor c)
    {
        return(QColor(RGBGetRValue(c), RGBGetGValue(c), RGBGetBValue(c)));
    }

    RGBColor ToRGB(const QColor& c)
    {
        return(ToRGBColor(c.red(), c.green(), c.blue()));
    }

    int ToPercent(unsigned int value, unsigned int a, unsigned int b)
    {
        /*-------------------------------------------------*\
        | Some devices count speed downwards (max < min)    |
        \*-------------------------------------------------*/
        if(a == b)
        {
            return(100);
        }

        double t = ((double)value - (double)a) / ((double)b - (double)a);
        t = (t < 0.0) ? 0.0 : ((t > 1.0) ? 1.0 : t);
        return((int)(t * 100.0 + 0.5));
    }

    unsigned int FromPercent(int percent, unsigned int a, unsigned int b)
    {
        double t = percent / 100.0;
        return((unsigned int)((double)a + ((double)b - (double)a) * t + 0.5));
    }

    QWidget* SliderRow(const QString& name, QSlider** slider, QLabel** value, QWidget* parent)
    {
        QWidget*        row     = new QWidget(parent);
        QHBoxLayout*    layout  = new QHBoxLayout(row);
        QLabel*         label   = TrapShackUi::MakeLabel(name, "CardText", row);

        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(14);

        label->setFixedWidth(84);

        *slider = new QSlider(Qt::Horizontal, row);
        (*slider)->setRange(0, 100);
        (*slider)->setCursor(Qt::PointingHandCursor);

        *value = TrapShackUi::MakeLabel("", "Value", row);
        (*value)->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        (*value)->setFixedWidth(44);

        layout->addWidget(label);
        layout->addWidget(*slider, 1);
        layout->addWidget(*value);

        return(row);
    }
}

TrapShackDeviceView::TrapShackDeviceView(RGBController* controller_ptr, QWidget* parent) : QWidget(parent)
{
    controller = controller_ptr;
    color      = CurrentColor();

    live_timer.setSingleShot(true);
    live_timer.setInterval(50);
    final_timer.setSingleShot(true);
    final_timer.setInterval(450);
    params_timer.setSingleShot(true);
    params_timer.setInterval(60);

    connect(&live_timer,   &QTimer::timeout, this, [this]() { PushColor(false); });
    connect(&final_timer,  &QTimer::timeout, this, [this]() { PushColor(true);  });
    connect(&params_timer, &QTimer::timeout, this, [this]() { PushModeParams(); });

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(16);

    /*-----------------------------------------------------*\
    | Effect and colour side by side when there is room     |
    \*-----------------------------------------------------*/
    QHBoxLayout* top = new QHBoxLayout();
    top->setSpacing(16);
    top->addWidget(BuildColorCard(), 0);
    top->addWidget(BuildEffectCard(), 1);
    layout->addLayout(top);

    layout->addWidget(BuildZonesCard());

    layout->addStretch(1);

    RefreshForMode();
}

/*---------------------------------------------------------*\
| Live LEDs: one dot per LED in its current colour, read    |
| from the device twice a second while the page is shown    |
\*---------------------------------------------------------*/
class LedPreview : public QWidget
{
public:
    LedPreview(RGBController* device, QWidget* parent) : QWidget(parent), controller(device)
    {
        setMinimumHeight(18);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        timer.setInterval(500);
        QObject::connect(&timer, &QTimer::timeout, this, [this]() { update(); });
    }

    bool hasHeightForWidth() const override { return(true); }

    int heightForWidth(int width) const override
    {
        int count   = Count();
        int per_row = qMax(1, (width + GAP) / (DOT + GAP));
        int rows    = qMax(1, (count + per_row - 1) / per_row);
        return(rows * DOT + (rows - 1) * GAP);
    }

    QSize sizeHint() const override { return(QSize(400, heightForWidth(400))); }

protected:
    void showEvent(QShowEvent*) override { timer.start(); }
    void hideEvent(QHideEvent*) override { timer.stop(); }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);

        int count   = Count();
        int per_row = qMax(1, (width() + GAP) / (DOT + GAP));

        /*-------------------------------------------------*\
        | Effects with their own colour (not per-LED) keep  |
        | the LED buffer dark: show the effect's colour     |
        \*-------------------------------------------------*/
        bool     use_mode   = false;
        RGBColor mode_color = 0;
        int      active     = controller->GetActiveMode();

        if(active >= 0 && controller->GetModeColorMode((unsigned int)active) == MODE_COLORS_MODE_SPECIFIC
                       && controller->GetModeColorsCount((unsigned int)active) > 0)
        {
            use_mode   = true;
            mode_color = controller->GetModeColor((unsigned int)active, 0);
        }

        for(int i = 0; i < count; i++)
        {
            RGBColor c = use_mode ? mode_color : controller->GetColor((unsigned int)i);
            QColor   color(RGBGetRValue(c), RGBGetGValue(c), RGBGetBValue(c));
            QRectF   dot((i % per_row) * (DOT + GAP), (i / per_row) * (DOT + GAP), DOT, DOT);

            /* Off LEDs show as an empty socket */
            if(color.red() + color.green() + color.blue() < 24)
            {
                painter.setBrush(TrapShackTheme::SurfaceHover());
                painter.drawEllipse(dot);
                continue;
            }

            QColor halo = color;
            halo.setAlpha(60);
            painter.setBrush(halo);
            painter.drawEllipse(dot);
            painter.setBrush(color);
            painter.drawEllipse(dot.adjusted(3, 3, -3, -3));
        }
    }

private:
    int Count() const { return(qMin<int>(controller ? (int)controller->GetLEDCount() : 0, 240)); }

    static const int DOT = 14;
    static const int GAP = 6;
    RGBController*  controller;
    QTimer          timer;
};

/*---------------------------------------------------------*\
| Cards                                                     |
\*---------------------------------------------------------*/
QWidget* TrapShackDeviceView::BuildEffectCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(22, 20, 22, 22);
    layout->setSpacing(14);

    layout->addWidget(TrapShackUi::MakeCardHeading("Effect", card));

    QWidget*             chips_host = new QWidget(card);
    TrapShackFlowLayout* chips      = new TrapShackFlowLayout(chips_host, 8, 8);

    for(unsigned int mode = 0; mode < controller->GetModeCount(); mode++)
    {
        QPushButton* chip = new QPushButton(QString::fromStdString(controller->GetModeName(mode)), chips_host);

        TrapShackUi::SetVariant(chip, "chip");
        chip->setCheckable(true);
        chip->setCursor(Qt::PointingHandCursor);

        if(ModeSavesToFlash((int)mode))
        {
            chip->setToolTip("Saved on the device itself, so it stays even when the PC is off");
        }

        connect(chip, &QPushButton::clicked, this, [this, mode]() { SelectMode((int)mode); });

        chips->addWidget(chip);
        mode_chips.append(chip);
    }

    layout->addWidget(chips_host);

    mode_hint = TrapShackUi::MakeLabel("", "Hint", card);
    mode_hint->setWordWrap(true);
    layout->addWidget(mode_hint);

    layout->addSpacing(4);
    layout->addWidget(TrapShackUi::MakeDivider(card));
    layout->addSpacing(4);

    brightness_row = SliderRow("Brightness", &brightness_slider, &brightness_value, card);
    speed_row      = SliderRow("Speed",      &speed_slider,      &speed_value,      card);

    connect(brightness_slider, &QSlider::valueChanged, this, [this](int value)
    {
        brightness_value->setText(QString("%1%").arg(value));
        if(!updating)
        {
            params_timer.start();
        }
    });

    connect(speed_slider, &QSlider::valueChanged, this, [this](int value)
    {
        speed_value->setText(QString("%1%").arg(value));
        if(!updating)
        {
            params_timer.start();
        }
    });

    layout->addWidget(brightness_row);
    layout->addWidget(speed_row);

    /*-----------------------------------------------------*\
    | What the device is showing right now                  |
    \*-----------------------------------------------------*/
    if(controller->GetLEDCount() > 0)
    {
        layout->addSpacing(2);
        layout->addWidget(TrapShackUi::MakeLabel(QString("Live LEDs  ·  %1").arg(controller->GetLEDCount()), "Hint", card));
        layout->addWidget(new LedPreview(controller, card));
    }

    layout->addStretch(1);

    /*-----------------------------------------------------*\
    | Actions                                               |
    \*-----------------------------------------------------*/
    QHBoxLayout*    actions     = new QHBoxLayout();
    QPushButton*    everywhere  = new QPushButton("Use this color on every device", card);
    QPushButton*    advanced    = new QPushButton("Advanced controls", card);

    everywhere->setCursor(Qt::PointingHandCursor);
    advanced->setCursor(Qt::PointingHandCursor);
    TrapShackUi::SetVariant(advanced, "ghost");
    advanced->setToolTip("Single-LED painting, zone editing and every option the device offers");

    connect(everywhere, &QPushButton::clicked, this, [this]() { emit ApplyColorEverywhere(color); });
    connect(advanced,   &QPushButton::clicked, this, [this]() { emit AdvancedRequested(); });

    actions->setSpacing(10);
    actions->addWidget(everywhere);
    actions->addStretch(1);
    actions->addWidget(advanced);
    layout->addLayout(actions);

    return(card);
}

QWidget* TrapShackDeviceView::BuildColorCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    color_card = card;
    card->setFixedWidth(300);

    layout->setContentsMargins(22, 20, 22, 22);
    layout->setSpacing(14);

    layout->addWidget(TrapShackUi::MakeCardHeading("Color", card));

    picker = new TrapShackColorPicker(card);
    picker->setColor(color);
    picker->setMinimumHeight(190);
    layout->addWidget(picker);

    connect(picker, &TrapShackColorPicker::colorChanged, this, [this](const QColor c) { SetColor(c, true); });

    QGridLayout* grid = new QGridLayout();
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(10);

    int index = 0;
    for(const Pick& pick : PICKS)
    {
        TrapShackSwatch* swatch = new TrapShackSwatch(pick.color, pick.name, 30, card);
        swatch->setCursor(Qt::PointingHandCursor);

        connect(swatch, &QAbstractButton::clicked, this, [this, swatch]() { SetColor(swatch->SwatchColor(), false); });

        grid->addWidget(swatch, index / 5, index % 5, Qt::AlignCenter);
        swatches.append(swatch);
        index++;
    }

    layout->addLayout(grid);

    color_hint = TrapShackUi::MakeLabel("", "Hint", card);
    color_hint->setWordWrap(true);
    layout->addWidget(color_hint);

    return(card);
}

QWidget* TrapShackDeviceView::BuildZonesCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(10);

    unsigned int zone_count = controller->GetZoneCount();

    layout->addWidget(TrapShackUi::MakeCardHeading(QString("Parts of this device  ·  %1").arg(zone_count), card));

    if(zone_count == 0)
    {
        layout->addWidget(TrapShackUi::MakeLabel("This device is lit as one piece.", "CardText", card));
        return(card);
    }

    for(unsigned int zone = 0; zone < zone_count; zone++)
    {
        if(zone > 0)
        {
            layout->addWidget(TrapShackUi::MakeDivider(card));
        }

        QWidget*        row     = new QWidget(card);
        QHBoxLayout*    rl      = new QHBoxLayout(row);
        QVBoxLayout*    text    = new QVBoxLayout();
        QLabel*         name    = TrapShackUi::MakeLabel(QString::fromStdString(controller->GetZoneName(zone)), "CardTitle", row);
        QLabel*         detail  = TrapShackUi::MakeLabel("", "Hint", row);

        rl->setContentsMargins(0, 6, 0, 6);
        rl->setSpacing(14);
        text->setSpacing(2);
        text->addWidget(name);
        text->addWidget(detail);
        rl->addLayout(text, 1);

        unsigned int flags     = controller->GetZoneFlags(zone);
        bool         resizable = (flags & (ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE | ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE_EFFECTS_ONLY)) != 0;
        unsigned int count     = controller->GetZoneLEDsCount(zone);

        if(resizable)
        {
            detail->setText("Light header. Set automatically; change it only if the last fans in a chain stay dark.");

            QLabel*   leds_label = TrapShackUi::MakeLabel("LEDs", "CardText", row);
            QSpinBox* spin       = new QSpinBox(row);

            spin->setRange((int)controller->GetZoneLEDsMin(zone), (int)controller->GetZoneLEDsMax(zone));
            spin->setValue((int)count);
            spin->setFixedWidth(96);
            spin->setKeyboardTracking(false);
            spin->setToolTip("How many LEDs are on this header in total (fans in a chain add up, often 8 to 24 each)");

            connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, zone](int value)
            {
                controller->ResizeZone((int)zone, value);

                ProfileManager* profiles = ResourceManager::get()->GetProfileManager();
                if(profiles != nullptr)
                {
                    profiles->SaveConfiguration();
                }

                emit LightingChanged();
            });

            rl->addWidget(leds_label);
            rl->addWidget(spin);
        }
        else
        {
            detail->setText(QString("%1 LED%2").arg(count).arg(count == 1 ? QString() : QString("s")));
        }

        layout->addWidget(row);
    }

    return(card);
}

/*---------------------------------------------------------*\
| Behaviour                                                 |
\*---------------------------------------------------------*/
bool TrapShackDeviceView::ModeTakesColor(int mode) const
{
    if((mode < 0) || ((unsigned int)mode >= controller->GetModeCount()))
    {
        return(false);
    }

    unsigned int flags = controller->GetModeFlags((unsigned int)mode);

    return((flags & MODE_FLAG_HAS_PER_LED_COLOR) || (flags & MODE_FLAG_HAS_MODE_SPECIFIC_COLOR));
}

bool TrapShackDeviceView::ModeSavesToFlash(int mode) const
{
    if((mode < 0) || ((unsigned int)mode >= controller->GetModeCount()))
    {
        return(false);
    }

    return((controller->GetModeFlags((unsigned int)mode) & MODE_FLAG_AUTOMATIC_SAVE) != 0);
}

QColor TrapShackDeviceView::CurrentColor() const
{
    int mode = controller->GetActiveMode();

    if((mode >= 0) && ((unsigned int)mode < controller->GetModeCount()))
    {
        unsigned int color_mode = controller->GetModeColorMode((unsigned int)mode);

        if((color_mode == MODE_COLORS_MODE_SPECIFIC) && (controller->GetModeColorsCount((unsigned int)mode) > 0))
        {
            return(ToQColor(controller->GetModeColor((unsigned int)mode, 0)));
        }

        if((color_mode == MODE_COLORS_PER_LED) && (controller->GetLEDCount() > 0))
        {
            return(ToQColor(controller->GetColor(0)));
        }
    }

    return(QColor(0xFF, 0x00, 0x00));
}

void TrapShackDeviceView::SelectMode(int mode)
{
    if(mode == controller->GetActiveMode())
    {
        RefreshForMode();
        return;
    }

    controller->SetActiveMode(mode);

    /*-----------------------------------------------------*\
    | Carry the current colour into the new mode            |
    \*-----------------------------------------------------*/
    if(ModeTakesColor(mode))
    {
        PushColor(true);
    }
    else
    {
        controller->UpdateMode();
    }

    RefreshForMode();
    emit LightingChanged();
}

void TrapShackDeviceView::RefreshForMode()
{
    int mode = controller->GetActiveMode();

    updating = true;

    for(int i = 0; i < mode_chips.size(); i++)
    {
        mode_chips[i]->setChecked(i == mode);
    }

    bool has_mode  = (mode >= 0) && ((unsigned int)mode < controller->GetModeCount());
    unsigned int f = has_mode ? controller->GetModeFlags((unsigned int)mode) : 0;

    bool takes_color = ModeTakesColor(mode);

    picker->setEnabled(takes_color);
    for(TrapShackSwatch* swatch : swatches)
    {
        swatch->setEnabled(takes_color);
    }

    color_hint->setText(takes_color ? QString() : QString("This effect picks its own colors."));
    color_hint->setVisible(!takes_color);

    bool has_brightness = has_mode && (f & MODE_FLAG_HAS_BRIGHTNESS);
    bool has_speed      = has_mode && (f & MODE_FLAG_HAS_SPEED);

    brightness_row->setVisible(has_brightness);
    speed_row->setVisible(has_speed);

    if(has_brightness)
    {
        brightness_slider->setValue(ToPercent(controller->GetModeBrightness((unsigned int)mode),
                                              controller->GetModeBrightnessMin((unsigned int)mode),
                                              controller->GetModeBrightnessMax((unsigned int)mode)));
        brightness_value->setText(QString("%1%").arg(brightness_slider->value()));
    }

    if(has_speed)
    {
        speed_slider->setValue(ToPercent(controller->GetModeSpeed((unsigned int)mode),
                                         controller->GetModeSpeedMin((unsigned int)mode),
                                         controller->GetModeSpeedMax((unsigned int)mode)));
        speed_value->setText(QString("%1%").arg(speed_slider->value()));
    }

    if(!has_mode)
    {
        mode_hint->setText("Pick an effect above.");
    }
    else if(ModeSavesToFlash(mode))
    {
        mode_hint->setText("This effect is stored on the device, so it stays on even with the PC off.");
    }
    else if((controller->GetModeName((unsigned int)mode) == "Direct") || (controller->GetModeName((unsigned int)mode) == "Custom"))
    {
        mode_hint->setText("Live mode: TrapShack RGB sets every LED. Used for synced effects across your devices.");
    }
    else
    {
        mode_hint->setText("Runs on the device itself, so it costs your PC nothing.");
    }

    updating = false;
}

void TrapShackDeviceView::SetColor(const QColor& new_color, bool from_picker)
{
    color = new_color;

    if(!from_picker)
    {
        updating = true;
        picker->setColor(new_color);
        updating = false;
    }

    int mode = controller->GetActiveMode();

    if(!ModeTakesColor(mode))
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Live while dragging, except modes that write flash:   |
    | those only get the colour you stop on                 |
    \*-----------------------------------------------------*/
    if(!ModeSavesToFlash(mode) && !live_timer.isActive())
    {
        live_timer.start();
    }

    final_timer.start();
}

void TrapShackDeviceView::PushColor(bool final_write)
{
    int mode = controller->GetActiveMode();

    if(!ModeTakesColor(mode))
    {
        return;
    }

    if(!final_write && ModeSavesToFlash(mode))
    {
        return;
    }

    unsigned int flags = controller->GetModeFlags((unsigned int)mode);
    RGBColor     value = ToRGB(color);

    if(flags & MODE_FLAG_HAS_PER_LED_COLOR)
    {
        if(controller->GetModeColorMode((unsigned int)mode) != MODE_COLORS_PER_LED)
        {
            controller->SetModeColorMode((unsigned int)mode, MODE_COLORS_PER_LED);
            controller->UpdateMode();
        }

        controller->SetAllColors(value);
        controller->UpdateLEDs();
    }
    else
    {
        unsigned int count = controller->GetModeColorsCount((unsigned int)mode);

        if(count == 0)
        {
            unsigned int wanted = controller->GetModeColorsMin((unsigned int)mode);
            count = (wanted > 0) ? wanted : 1;
            controller->SetModeColorsCount((unsigned int)mode, count);
        }

        for(unsigned int i = 0; i < count; i++)
        {
            controller->SetModeColor((unsigned int)mode, i, value);
        }

        controller->SetModeColorMode((unsigned int)mode, MODE_COLORS_MODE_SPECIFIC);
        controller->UpdateMode();
    }

    if(final_write)
    {
        emit LightingChanged();
    }
}

void TrapShackDeviceView::PushModeParams()
{
    int mode = controller->GetActiveMode();

    if((mode < 0) || ((unsigned int)mode >= controller->GetModeCount()))
    {
        return;
    }

    unsigned int m = (unsigned int)mode;
    unsigned int f = controller->GetModeFlags(m);

    if(f & MODE_FLAG_HAS_BRIGHTNESS)
    {
        controller->SetModeBrightness(m, FromPercent(brightness_slider->value(), controller->GetModeBrightnessMin(m), controller->GetModeBrightnessMax(m)));
    }

    if(f & MODE_FLAG_HAS_SPEED)
    {
        controller->SetModeSpeed(m, FromPercent(speed_slider->value(), controller->GetModeSpeedMin(m), controller->GetModeSpeedMax(m)));
    }

    controller->UpdateMode();
    emit LightingChanged();
}

/*---------------------------------------------------------*\
| The new device page                                       |
\*---------------------------------------------------------*/
QVariantList TrapShackDeviceView::AppModes() const
{
    QVariantList list;

    for(unsigned int mode = 0; mode < controller->GetModeCount(); mode++)
    {
        QVariantMap item;
        item["index"] = (int)mode;
        item["name"]  = QString::fromStdString(controller->GetModeName(mode));
        item["flash"] = ModeSavesToFlash((int)mode);
        item["color"] = ModeTakesColor((int)mode);
        list.append(item);
    }

    return(list);
}

int TrapShackDeviceView::AppMode() const            { return(controller->GetActiveMode()); }
QString TrapShackDeviceView::AppModeHint() const    { return(mode_hint != nullptr ? mode_hint->text() : QString()); }
bool TrapShackDeviceView::AppTakesColor() const     { return(ModeTakesColor(controller->GetActiveMode())); }
bool TrapShackDeviceView::AppHasBrightness() const  { return(brightness_row != nullptr && !brightness_row->isHidden()); }
int TrapShackDeviceView::AppBrightness() const      { return(brightness_slider != nullptr ? brightness_slider->value() : 100); }
bool TrapShackDeviceView::AppHasSpeed() const       { return(speed_row != nullptr && !speed_row->isHidden()); }
int TrapShackDeviceView::AppSpeed() const           { return(speed_slider != nullptr ? speed_slider->value() : 50); }

void TrapShackDeviceView::AppSelectMode(int mode)
{
    SelectMode(mode);
    emit AppStateChanged();
}

void TrapShackDeviceView::AppSetColor(const QColor& new_color)
{
    SetColor(new_color, false);
    emit AppStateChanged();
}

void TrapShackDeviceView::AppSetBrightness(int value)
{
    if(brightness_slider != nullptr) brightness_slider->setValue(value);
    emit AppStateChanged();
}

void TrapShackDeviceView::AppSetSpeed(int value)
{
    if(speed_slider != nullptr) speed_slider->setValue(value);
    emit AppStateChanged();
}

QVariantList TrapShackDeviceView::AppZones() const
{
    QVariantList list;

    for(unsigned int z = 0; z < controller->GetZoneCount(); z++)
    {
        QVariantMap item;
        unsigned int count = controller->GetZoneLEDsCount(z);
        zone_type    type  = controller->GetZoneType(z);

        item["name"]  = QString::fromStdString(controller->GetZoneDisplayName(z).empty() ? controller->GetZoneName(z) : controller->GetZoneDisplayName(z));
        item["start"] = (int)controller->GetZoneStartIndex(z);
        item["count"] = (int)count;

        QString shape = "linear";
        if(count <= 1)                                                  shape = "single";
        else if(type == ZONE_TYPE_LINEAR_LOOP)                          shape = "ring";
        else if(type == ZONE_TYPE_MATRIX || type == ZONE_TYPE_MATRIX_LOOP_X || type == ZONE_TYPE_MATRIX_LOOP_Y) shape = "matrix";

        if(shape == "matrix")
        {
            unsigned int        w    = controller->GetZoneMatrixMapWidth(z);
            unsigned int        h    = controller->GetZoneMatrixMapHeight(z);
            const unsigned int* data = controller->GetZoneMatrixMapData(z);

            if(w == 0 || h == 0 || data == nullptr)
            {
                shape = "linear";
            }
            else
            {
                QVariantList map;
                for(unsigned int i = 0; i < w * h; i++)
                {
                    map.append(data[i] == 0xFFFFFFFF ? -1 : (int)data[i]);
                }
                item["w"]   = (int)w;
                item["h"]   = (int)h;
                item["map"] = map;
            }
        }

        item["shape"] = shape;
        list.append(item);
    }

    return(list);
}

QStringList TrapShackDeviceView::AppLeds() const
{
    QStringList list;
    unsigned int count = controller->GetLEDCount();
    int          mode  = controller->GetActiveMode();

    /* A mode with its own colours shows those on every LED */
    bool   specific = false;
    QColor shared;
    if((mode >= 0) && ((unsigned int)mode < controller->GetModeCount())
    && (controller->GetModeColorMode((unsigned int)mode) == MODE_COLORS_MODE_SPECIFIC)
    && (controller->GetModeColorsCount((unsigned int)mode) > 0))
    {
        specific = true;
        shared   = ToQColor(controller->GetModeColor((unsigned int)mode, 0));
    }

    for(unsigned int led = 0; led < count; led++)
    {
        list.append((specific ? shared : ToQColor(controller->GetColor(led))).name());
    }

    return(list);
}

/*---------------------------------------------------------*\
| Painting single lights: needs a mode that takes a colour  |
| per LED (usually Direct). Switches to it when needed      |
\*---------------------------------------------------------*/
bool TrapShackDeviceView::AppCanPaint() const
{
    for(unsigned int mode = 0; mode < controller->GetModeCount(); mode++)
    {
        if(controller->GetModeFlags(mode) & MODE_FLAG_HAS_PER_LED_COLOR)
        {
            return(true);
        }
    }
    return(false);
}

bool TrapShackDeviceView::EnsurePerLed()
{
    int  active  = controller->GetActiveMode();
    auto per_led = [this](int mode) { return(mode >= 0 && (controller->GetModeFlags((unsigned int)mode) & MODE_FLAG_HAS_PER_LED_COLOR)); };

    if(!per_led(active))
    {
        int found = -1;
        for(unsigned int mode = 0; mode < controller->GetModeCount(); mode++)
        {
            if(!per_led((int)mode))
            {
                continue;
            }
            if(QString::fromStdString(controller->GetModeName(mode)).compare("Direct", Qt::CaseInsensitive) == 0)
            {
                found = (int)mode;
                break;
            }
            if(found < 0)
            {
                found = (int)mode;
            }
        }

        if(found < 0)
        {
            return(false);
        }

        controller->SetActiveMode(found);
        active = found;
        RefreshForMode();
        paint_mode_changed = true;
    }

    if(controller->GetModeColorMode((unsigned int)active) != MODE_COLORS_PER_LED)
    {
        controller->SetModeColorMode((unsigned int)active, MODE_COLORS_PER_LED);
        controller->UpdateMode();
        RefreshForMode();
        paint_mode_changed = true;
    }
    return(true);
}

void TrapShackDeviceView::AppPaint(const QVariantList& leds, const QColor& new_color)
{
    if(leds.isEmpty() || !EnsurePerLed())
    {
        return;
    }

    RGBColor     value = ToRGB(new_color);
    unsigned int count = controller->GetLEDCount();

    for(const QVariant& led : leds)
    {
        int index = led.toInt();
        if(index >= 0 && (unsigned int)index < count)
        {
            controller->SetColor((unsigned int)index, value);
        }
    }
    Painted();
}

/* Every light at once, as when a stroke is taken back */
void TrapShackDeviceView::AppShowLeds(const QStringList& colors)
{
    if(colors.isEmpty() || !EnsurePerLed())
    {
        return;
    }

    for(int led = 0; led < colors.size() && (unsigned int)led < controller->GetLEDCount(); led++)
    {
        controller->SetColor((unsigned int)led, ToRGB(QColor(colors[led])));
    }
    Painted();
}

void TrapShackDeviceView::Painted()
{
    controller->UpdateLEDs();
    emit LightingChanged();

    /* Only a mode switch changes what the page shows; the lights
       themselves are read live */
    if(paint_mode_changed)
    {
        paint_mode_changed = false;
        emit AppStateChanged();
    }
}
