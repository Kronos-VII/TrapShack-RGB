/*---------------------------------------------------------*\
| TrapShackFansPage.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFansPage.h"
#include "TrapShackHeat.h"
#include "TrapShackSmokeTest.h"
#include "TrapShackFanProfile.h"
#include "TrapShackFanClient.h"
#include "LogManager.h"
#ifdef _WIN32
#include "TrapShackService.h"
#endif
#include <thread>
#include "TrapShackFanCurve.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"
#include "TrapShackRGBFont.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QtMath>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QAbstractItemView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLineEdit>
#include <QJsonArray>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

namespace
{
    enum UnavailableKind
    {
        ACTION_NONE,
        ACTION_TURN_ON_SERVICE,
        ACTION_UPDATE_SERVICE,
        ACTION_RETRY
    };

    struct PresetInfo
    {
        const char* key;
        const char* title;
        const char* caption;
        int         level;      /* bars lit, 0 = custom */
    };

    const PresetInfo PRESETS[] =
    {
        { "quiet",       "Quiet",       "Near silent, cool enough",  1 },
        { "balanced",    "Balanced",    "Quiet idle, cool gaming",   2 },
        { "performance", "Performance", "Coolest under load",        3 },
        { "full",        "Full speed",  "Every case fan at 100%",    4 },
        { "custom",      "Custom",      "Your own curves",    0 },
    };

    /*-----------------------------------------------------*\
    | Preset tile: name, a short line and a speed meter     |
    \*-----------------------------------------------------*/
    class PresetTile : public QAbstractButton
    {
    public:
        PresetTile(const PresetInfo& info_ref, QWidget* parent) : QAbstractButton(parent), info(info_ref)
        {
            setCheckable(true);
            setCursor(Qt::PointingHandCursor);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            setMinimumSize(110, 92);
        }

        QString Key() const { return(QString(info.key)); }
        QSize   sizeHint() const override { return(QSize(150, 92)); }

    protected:
        void enterEvent(QEnterEvent_t* event) override { hovered = true;  update(); QAbstractButton::enterEvent(event); }
        void leaveEvent(QEvent* event) override        { hovered = false; update(); QAbstractButton::leaveEvent(event); }

        void paintEvent(QPaintEvent*) override
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing, true);

            TrapShackTheme* theme = TrapShackTheme::Get();
            QRectF          body  = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
            bool            on    = isChecked();
            bool            live  = isEnabled();

            painter.setPen(QPen(hovered && live ? QColor(0x34, 0x34, 0x3D) : QColor(0x26, 0x26, 0x2D), 1.0));
            painter.setBrush(hovered && live ? QColor(0x1F, 0x1F, 0x25) : QColor(0x17, 0x17, 0x1C));
            painter.drawRoundedRect(body, 14.0, 14.0);

            if(on)
            {
                painter.setPen(QPen(live ? theme->Accent() : TrapShackTheme::TextMuted(), 1.6));
                painter.setBrush(theme->AccentSoft(live ? 22 : 8));
                painter.drawRoundedRect(body.adjusted(0.3, 0.3, -0.3, -0.3), 14.0, 14.0);
            }

            /*---------------------------------------------*\
            | Speed meter (bars) or a little curve          |
            \*---------------------------------------------*/
            QColor lit   = (on && live) ? theme->Accent() : TrapShackTheme::TextSecondary();
            QColor unlit = QColor(0x2C, 0x2C, 0x34);
            QPointF origin(body.left() + 16.0, body.top() + 30.0);

            painter.setPen(Qt::NoPen);

            if(info.level > 0)
            {
                for(int bar = 0; bar < 4; bar++)
                {
                    double h = 6.0 + bar * 4.0;
                    painter.setBrush(bar < info.level ? lit : unlit);
                    painter.drawRoundedRect(QRectF(origin.x() + bar * 7.0, origin.y() - h, 4.0, h), 1.5, 1.5);
                }
            }
            else
            {
                QPainterPath curve;
                curve.moveTo(origin.x(), origin.y() - 3.0);
                curve.cubicTo(origin.x() + 10.0, origin.y() - 3.0, origin.x() + 14.0, origin.y() - 18.0, origin.x() + 26.0, origin.y() - 18.0);
                painter.setPen(QPen(lit, 2.2, Qt::SolidLine, Qt::RoundCap));
                painter.setBrush(Qt::NoBrush);
                painter.drawPath(curve);
            }

            painter.setPen(live ? TrapShackTheme::TextPrimary() : TrapShackTheme::TextMuted());
            painter.setFont(TrapShackTheme::UiFont(10.5, 600));
            painter.drawText(QRectF(body.left() + 16.0, body.top() + 40.0, body.width() - 24.0, 22.0), Qt::AlignLeft | Qt::AlignVCenter, info.title);

            painter.setPen(TrapShackTheme::TextMuted());
            painter.setFont(TrapShackTheme::UiFont(8.5));
            painter.drawText(QRectF(body.left() + 16.0, body.top() + 62.0, body.width() - 24.0, 18.0), Qt::AlignLeft | Qt::AlignVCenter,
                             QFontMetrics(painter.font()).elidedText(info.caption, Qt::ElideRight, (int)body.width() - 28));
        }

    private:
        PresetInfo  info;
        bool        hovered = false;
    };

    QJsonArray CurveToJson(const QVector<QPointF>& points)
    {
        QJsonArray array;

        for(const QPointF& point : points)
        {
            array.append(QJsonArray({ point.x(), point.y() }));
        }

        return(array);
    }

    QVector<QPointF> CurveFromJson(const QJsonArray& array)
    {
        QVector<QPointF> points;

        for(const QJsonValue& value : array)
        {
            QJsonArray pair = value.toArray();

            if(pair.size() == 2)
            {
                points.append(QPointF(pair[0].toDouble(), pair[1].toDouble()));
            }
        }

        return(points);
    }
}

/*---------------------------------------------------------*\
| One fan: name, speed, and its settings when opened        |
\*---------------------------------------------------------*/
/*---------------------------------------------------------*\
| A thin rounded meter: fan speed, temperature              |
\*---------------------------------------------------------*/
class MeterBar : public QWidget
{
public:
    explicit MeterBar(int width, QWidget* parent) : QWidget(parent)
    {
        setFixedHeight(6);
        if(width > 0) setFixedWidth(width);
        else          setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    void SetValue(double fraction, const QColor& color)
    {
        fraction = qBound(0.0, fraction, 1.0);
        if(qFuzzyCompare(fraction + 1.0, value + 1.0) && color == fill) return;
        value = fraction;
        fill  = color;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);

        QRectF track = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        qreal  r     = track.height() / 2.0;

        painter.setBrush(TrapShackTheme::SurfaceHover());
        painter.drawRoundedRect(track, r, r);

        if(value > 0.0)
        {
            QRectF filled = track;
            filled.setWidth(qMax(track.height(), track.width() * value));
            painter.setBrush(fill);
            painter.drawRoundedRect(filled, r, r);
        }
    }

private:
    double  value = 0.0;
    QColor  fill;
};

static QColor TemperatureColor(const char* kind, double celsius)
{
    const TrapShackHeat::Colour colour = TrapShackHeat::Paint(*TrapShackHeat::Of(kind), celsius);
    return(QColor(colour.r, colour.g, colour.b));
}

class FanRow : public QFrame
{
public:
    FanRow(TrapShackFansPage* page_ref, const QString& fan_id, QWidget* parent) : QFrame(parent), page(page_ref), id(fan_id)
    {
        setObjectName("FanRow");

        QVBoxLayout* outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 14, 0, 14);
        outer->setSpacing(14);

        /*-------------------------------------------------*\
        | Summary line                                      |
        \*-------------------------------------------------*/
        QHBoxLayout* line = new QHBoxLayout();
        line->setSpacing(14);

        QLabel* icon = new QLabel(this);
        icon->setObjectName("PairIcon");
        icon->setFixedSize(40, 40);
        icon->setAlignment(Qt::AlignCenter);
        QFont icon_font = TrapShackRGBFont::GetFont();
        icon_font.setPixelSize(20);
        icon->setFont(icon_font);
        icon->setText(TrapShackRGBFont::icon(TrapShackRGBFont::cooler));

        QVBoxLayout* texts = new QVBoxLayout();
        texts->setSpacing(2);
        name_label   = TrapShackUi::MakeLabel("", "CardTitle", this);
        detail_label = TrapShackUi::MakeLabel("", "Hint", this);
        texts->addWidget(name_label);
        texts->addWidget(detail_label);

        rpm_label = TrapShackUi::MakeLabel("", "CardText", this);
        rpm_label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        rpm_label->setMinimumWidth(96);

        percent_label = TrapShackUi::MakeLabel("", "Value", this);
        percent_label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        percent_label->setMinimumWidth(46);

        speed_bar = new MeterBar(140, this);

        QPushButton* find = new QPushButton("Find", this);
        find->setToolTip("Spin this fan at full speed for 5 seconds so you can see which one it is");
        find->setCursor(Qt::PointingHandCursor);
        TrapShackUi::SetVariant(find, "ghost");
        QObject::connect(find, &QPushButton::clicked, this, [this]() { page->Identify(id); });

        QPushButton* rename = new QPushButton("Rename", this);
        rename->setCursor(Qt::PointingHandCursor);
        TrapShackUi::SetVariant(rename, "ghost");
        QObject::connect(rename, &QPushButton::clicked, this, [this]()
        {
            bool    ok   = false;
            QString text = QInputDialog::getText(this, "Rename fan", "Name this fan, for example Front intake or CPU cooler:",
                                                 QLineEdit::Normal, name_label->text(), &ok);
            if(ok)
            {
                QJsonObject change;
                change["name"] = text.trimmed();
                page->SendFan(id, change);
            }
        });

        adjust = new QPushButton("Adjust", this);
        adjust->setCheckable(true);
        adjust->setCursor(Qt::PointingHandCursor);
        QObject::connect(adjust, &QPushButton::toggled, this, [this](bool open) { details->setVisible(open); adjust->setText(open ? "Done" : "Adjust"); });

        line->addWidget(icon, 0, Qt::AlignVCenter);
        line->addLayout(texts, 1);
        line->addWidget(rpm_label);
        line->addSpacing(6);
        line->addWidget(speed_bar, 0, Qt::AlignVCenter);
        line->addWidget(percent_label);
        line->addSpacing(8);
        line->addWidget(find);
        line->addWidget(rename);
        line->addWidget(adjust);
        outer->addLayout(line);

        /*-------------------------------------------------*\
        | Settings, shown when adjusting                    |
        \*-------------------------------------------------*/
        details = new QWidget(this);
        QVBoxLayout* d = new QVBoxLayout(details);
        d->setContentsMargins(54, 0, 0, 4);
        d->setSpacing(12);

        QHBoxLayout* choices = new QHBoxLayout();
        choices->setSpacing(12);

        source_combo = new QComboBox(details);
        source_combo->addItem("Follows the CPU temperature", "cpu");
        source_combo->addItem("Follows the GPU temperature", "gpu");
        source_combo->addItem("Follows whichever is hotter", "max");
        source_combo->addItem("Follows the cooler's liquid", "liquid");
        source_combo->addItem("Follows the VRM temperature", "vrm");

        mode_combo = new QComboBox(details);
        mode_combo->addItem("Use the preset", "preset");
        mode_combo->addItem("Custom curve", "curve");
        mode_combo->addItem("Fixed speed", "fixed");
        mode_combo->addItem("Let the BIOS control it", "auto");

        /* What is on a plug: only you can say, and a pump needs its own limits */
        role_combo = new QComboBox(details);
        role_combo->setAccessibleName("What is on this plug");
        role_combo->addItem("What's on this plug?",                       "");
        role_combo->addItem("Case fans",                                  "fans");
        role_combo->addItem("Radiator fans",                              "radiator");
        role_combo->addItem("VRM fan",                                    "vrm");
        role_combo->addItem("Pump, full speed only",                      "pump unknown");
        role_combo->addItem("Pump, Arctic Liquid Freezer III",            "pump arctic");
        role_combo->addItem("Pump its maker says can be slowed",          "pump adjustable");
        role_combo->addItem("Whole cooler, full speed only",              "aio unknown");
        role_combo->addItem("Whole cooler, Arctic Liquid Freezer III",    "aio arctic");
        role_combo->addItem("Whole cooler whose pump can be slowed",      "aio adjustable");

        run_check = new QCheckBox("Let TrapShack run it", details);

        QObject::connect(role_combo, QOverload<int>::of(&QComboBox::activated), this, [this](int)
        {
            const QStringList said = role_combo->currentData().toString().split(' ');
            if(!said[0].isEmpty()) page->SendFan(id, QJsonObject { { "role", said[0] }, { "cooler", said.value(1) } });
        });

        QObject::connect(run_check, &QCheckBox::clicked, this, [this](bool on) { page->SendFan(id, QJsonObject { { "on", on } }); });

        choices->addWidget(role_combo);
        choices->addWidget(run_check);
        choices->addWidget(mode_combo);
        choices->addWidget(source_combo);
        choices->addStretch(1);
        d->addLayout(choices);

        QObject::connect(source_combo, QOverload<int>::of(&QComboBox::activated), this, [this](int)
        {
            QJsonObject change;
            change["source"] = source_combo->currentData().toString();
            page->SendFan(id, change);
        });

        QObject::connect(mode_combo, QOverload<int>::of(&QComboBox::activated), this, [this](int)
        {
            QString     mode = mode_combo->currentData().toString();
            QJsonObject change;
            change["mode"] = mode;

            /*---------------------------------------------*\
            | A new custom curve starts from the preset     |
            \*---------------------------------------------*/
            if((mode == "curve") && curve->Points().size() < 2)
            {
                QString base = page->CurrentPreset();
                QVector<QPointF> start = shape.size() >= 2 ? shape : TrapShackFansPage::PresetCurve((base == "custom" || base == "full") ? QString("balanced") : base);
                if(shape.size() >= 2) change["source"] = source_combo->currentData().toString();
                curve->SetPoints(start);
                change["curve"] = CurveToJson(start);
            }

            ShowModeControls(mode);
            page->SendFan(id, change);
        });

        /*-------------------------------------------------*\
        | Fixed speed                                       |
        \*-------------------------------------------------*/
        fixed_row = new QWidget(details);
        QHBoxLayout* fixed_layout = new QHBoxLayout(fixed_row);
        fixed_layout->setContentsMargins(0, 0, 0, 0);
        fixed_layout->setSpacing(16);

        fixed_slider = new QSlider(Qt::Horizontal, fixed_row);
        fixed_slider->setRange(20, 100);
        fixed_slider->setCursor(Qt::PointingHandCursor);
        fixed_value = TrapShackUi::MakeLabel("50%", "Value", fixed_row);
        fixed_value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        fixed_value->setMinimumWidth(42);

        fixed_layout->addWidget(TrapShackUi::MakeLabel("Speed", "CardText", fixed_row));
        fixed_layout->addWidget(fixed_slider, 1);
        fixed_layout->addWidget(fixed_value);
        d->addWidget(fixed_row);

        QObject::connect(fixed_slider, &QSlider::valueChanged, this, [this](int value) { fixed_value->setText(QString("%1%").arg(value)); });
        QObject::connect(fixed_slider, &QSlider::sliderReleased, this, [this]() { SendFixed(); });
        QObject::connect(fixed_slider, &QSlider::actionTriggered, this, [this](int action)
        {
            if(action != QAbstractSlider::SliderMove)
            {
                QTimer::singleShot(0, this, [this]() { SendFixed(); });
            }
        });

        /*-------------------------------------------------*\
        | Curve                                             |
        \*-------------------------------------------------*/
        curve = new TrapShackFanCurve(details);
        d->addWidget(curve);

        curve_hint = TrapShackUi::MakeLabel("Drag the points. The white dot is where this fan is right now.", "Hint", details);
        d->addWidget(curve_hint);

        QObject::connect(curve, &TrapShackFanCurve::curveEdited, this, [this](QVector<QPointF> points)
        {
            QJsonObject change;
            change["mode"]  = QString("curve");
            change["curve"] = CurveToJson(points);
            page->SendFan(id, change);
        });

        details->setVisible(false);
        outer->addWidget(details);

        ShowModeControls("preset");
    }

    void Update(const QJsonObject& fan, const QString& preset, bool enabled, double cpu, double gpu, double liquid, double vrm)
    {
        QString name    = fan.value("name").toString();
        QString mode    = fan.value("mode").toString("preset");
        QString source  = fan.value("source").toString("cpu");
        double  rpm     = fan.value("rpm").toDouble(-1);
        double  percent = fan.value("percent").toDouble(-1);
        bool    driven  = fan.value("software").toBool();
        bool    part    = fan.value("part").toBool();           /* a pump or VRM fan: it has its own switch */
        bool    plug    = fan.value("plug").toBool();
        bool    unnamed = fan.value("unnamed").toBool();

        /* A plug nobody has named stays with the motherboard */
        enabled = (part || unnamed) ? fan.value("on").toBool() : enabled;

        name_label->setText(name);

        detail_label->setText(QString("%1  ·  %2").arg(fan.value("hardware").toString(), HowItRuns(fan, preset, enabled)));

        rpm_label->setText((rpm >= 0) ? QString("%1 RPM").arg(QLocale().toString(qRound(rpm))) : QString());
        percent_label->setText((percent >= 0 && (driven || percent > 0)) ? QString("%1%").arg(qRound(percent)) : QString("--"));
        speed_bar->SetValue(percent > 0 ? percent / 100.0 : 0.0,
                            (driven && enabled) ? TrapShackTheme::Get()->Accent() : TrapShackTheme::TextMuted());

        if(!source_combo->view()->isVisible())
        {
            source_combo->setCurrentIndex(qMax(0, source_combo->findData(source)));
        }

        if(!mode_combo->view()->isVisible())
        {
            mode_combo->setCurrentIndex(qMax(0, mode_combo->findData(mode)));
        }

        role_combo->setVisible(plug);
        run_check->setVisible(part);
        run_check->setEnabled(!unnamed || enabled);
        run_check->setChecked(part && enabled);

        if(!role_combo->view()->isVisible())
        {
            const QString role  = unnamed ? QString() : fan.value("role").toString();
            const double  floor = fan.value("floor").toDouble();
            const QString limit = (role == "pump" || role == "aio") ? (floor >= 100 ? " unknown" : floor >= 60 ? " adjustable" : " arctic") : "";
            role_combo->setCurrentIndex(qMax(0, role_combo->findData(role + limit)));
        }

        if(!fixed_slider->isSliderDown())
        {
            fixed_slider->blockSignals(true);
            fixed_slider->setMinimum(qBound(0, qCeil(fan.value("floor").toDouble(20)), 100));
            fixed_slider->setValue(qRound(fan.value("fixed").toDouble(50)));
            fixed_slider->blockSignals(false);
            fixed_value->setText(QString("%1%").arg(fixed_slider->value()));
        }

        QVector<QPointF> points = CurveFromJson(fan.value("curve").toArray());

        shape = CurveFromJson(fan.value("shape").toArray());

        if(points.size() < 2 && shape.size() >= 2)
        {
            points = shape;
        }
        else if(points.size() < 2)
        {
            points = TrapShackFansPage::PresetCurve((preset == "custom" || preset == "full") ? QString("balanced") : preset, source);
        }

        curve->SetPoints(points);

        double temp = (source == "gpu") ? gpu : (source == "max") ? qMax(cpu, gpu) : (source == "liquid" && liquid >= 0) ? liquid : (source == "vrm" && vrm >= 0) ? vrm : cpu;
        curve->SetLive(temp, percent);

        ShowModeControls(mode);

        mode_combo->setEnabled(enabled);
        source_combo->setEnabled(enabled && mode != "auto" && mode != "fixed");
        fixed_slider->setEnabled(enabled);
        curve->setEnabled(enabled);
    }

    bool IsBusy() const
    {
        return(fixed_slider->isSliderDown() || curve->IsDragging());
    }

private:
    /* In words: who runs this fan right now, and by what */
    static QString HowItRuns(const QJsonObject& fan, const QString& preset, bool enabled)
    {
        const QString mode   = fan.value("mode").toString("preset");
        const QString source = fan.value("source").toString("cpu");

        if((!enabled && !fan.value("software").toBool()) || mode == "auto")
        {
            return(fan.value("unnamed").toBool() ? "BIOS control until you say what it is" : "BIOS control");
        }
        if(fan.value("card_auto").toBool())
        {
            return("Controlled by the graphics card");
        }
        if(fan.value("pump").toBool() && mode == "preset" && preset != "full")
        {
            return("Steady pump speed");
        }
        if(fan.value("synced").toBool())
        {
            return(QString("Matched at %1 RPM").arg(QLocale().toString(qRound(fan.value("target_rpm").toDouble()))));
        }
        if(preset == "full")
        {
            return("Full speed");
        }
        if(mode == "fixed")
        {
            return(QString("Fixed at %1%").arg(qRound(fan.value("fixed").toDouble(50))));
        }

        const QString follows = (source == "vrm") ? "VRMs" : (source == "gpu") ? "GPU" : (source == "max") ? "hottest of CPU and GPU"
                              : (source == "liquid") ? "cooler's liquid" : "CPU";
        return(QString("Follows the %1").arg(follows));
    }

    void ShowModeControls(const QString& mode)
    {
        fixed_row->setVisible(mode == "fixed");
        curve->setVisible(mode == "curve");
        curve_hint->setVisible(mode == "curve");
    }

    void SendFixed()
    {
        QJsonObject change;
        change["mode"]  = QString("fixed");
        change["fixed"] = fixed_slider->value();
        page->SendFan(id, change);
    }

    TrapShackFansPage*  page;
    QString             id;
    QLabel*             name_label;
    QLabel*             detail_label;
    QLabel*             rpm_label;
    QLabel*             percent_label;
    MeterBar*           speed_bar;
    QPushButton*        adjust;
    QWidget*            details;
    QComboBox*          role_combo;
    QCheckBox*          run_check;
    QVector<QPointF>    shape;              /* a pump's or VRM fan's preset */
    QComboBox*          source_combo;
    QComboBox*          mode_combo;
    QWidget*            fixed_row;
    QSlider*            fixed_slider;
    QLabel*             fixed_value;
    TrapShackFanCurve*  curve;
    QLabel*             curve_hint;
};

/*---------------------------------------------------------*\
| Page                                                      |
\*---------------------------------------------------------*/
TrapShackFansPage::TrapShackFansPage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;
    client = new TrapShackFanClient(this);

    connect(client, &TrapShackFanClient::Reply,       this, &TrapShackFansPage::onReply);
    connect(client, &TrapShackFanClient::Unreachable, this, &TrapShackFansPage::onUnreachable);
    connect(client, &TrapShackFanClient::CaughtUp,    this, &TrapShackFansPage::onCaughtUp);

    QVBoxLayout* body = TrapShackUi::MakeScrollPage(this);

    TrapShackUi::MakePageHeader(body, "Fan Control",
        "Quiet when you want it, cool when you need it. Your fans keep these settings with the app closed.");

    /*-----------------------------------------------------*\
    | Shown when fan control can't run yet                  |
    \*-----------------------------------------------------*/
    unavailable_card = TrapShackUi::MakeCard(this);
    QVBoxLayout* message = new QVBoxLayout(unavailable_card);
    message->setContentsMargins(24, 22, 24, 24);
    message->setSpacing(10);

    unavailable_title  = TrapShackUi::MakeLabel("", "CardTitle", unavailable_card);
    unavailable_text   = TrapShackUi::MakeLabel("", "CardText", unavailable_card);
    unavailable_text->setWordWrap(true);
    unavailable_action = new QPushButton(unavailable_card);
    unavailable_action->setCursor(Qt::PointingHandCursor);
    TrapShackUi::SetVariant(unavailable_action, "primary");

    connect(unavailable_action, &QPushButton::clicked, this, &TrapShackFansPage::FixUnavailable);

    message->addWidget(unavailable_title);
    message->addWidget(unavailable_text);
    message->addSpacing(6);
    message->addWidget(unavailable_action, 0, Qt::AlignLeft);
    body->addWidget(unavailable_card);

    /*-----------------------------------------------------*\
    | Content                                               |
    \*-----------------------------------------------------*/
    content = new QWidget(this);
    QVBoxLayout* content_layout = new QVBoxLayout(content);
    content_layout->setContentsMargins(0, 0, 0, 0);
    content_layout->setSpacing(20);

    content_layout->addWidget(BuildModeCard());
    content_layout->addWidget(BuildTemperatureCard());
    content_layout->addWidget(BuildFansCard());
    body->addWidget(content);
    body->addStretch(1);

    content->setVisible(false);
    ShowUnavailable("Starting Fan Control", "Looking for your fans and temperature sensors…", QString(), ACTION_NONE);

    poll_timer.setInterval(1000);
    connect(&poll_timer, &QTimer::timeout, this, [this]() { if(!window->isMinimized()) onPoll(); });
}

QVector<QPointF> TrapShackFansPage::PresetCurve(const QString& key, const QString& source)
{
    /*-----------------------------------------------------*\
    | Same liquid and CPU curves as the fan engine, which   |
    | sends a pump's or VRM fan's own along with its status |
    \*-----------------------------------------------------*/
    if(source == "liquid")
    {
        if(key == "quiet")       return(QVector<QPointF>{ QPointF(30, 25), QPointF(35, 35), QPointF(39, 55), QPointF(43, 100) });
        if(key == "performance") return(QVector<QPointF>{ QPointF(28, 40), QPointF(32, 60), QPointF(36, 85), QPointF(40, 100) });
        return(QVector<QPointF>{ QPointF(29, 30), QPointF(34, 45), QPointF(38, 70), QPointF(42, 100) });
    }

    if(key == "quiet")
    {
        return(QVector<QPointF>{ QPointF(40, 25), QPointF(60, 30), QPointF(70, 40), QPointF(80, 60), QPointF(90, 100) });
    }

    if(key == "performance")
    {
        return(QVector<QPointF>{ QPointF(40, 40), QPointF(55, 55), QPointF(70, 75), QPointF(80, 90), QPointF(85, 100) });
    }

    return(QVector<QPointF>{ QPointF(40, 30), QPointF(55, 40), QPointF(70, 55), QPointF(80, 75), QPointF(90, 100) });
}

QWidget* TrapShackFansPage::BuildModeCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 20, 24, 24);
    layout->setSpacing(16);

    QHBoxLayout* title_row = new QHBoxLayout();
    title_row->addWidget(TrapShackUi::MakeLabel("Mode", "GroupTitle", card));
    title_row->addStretch(1);

    QLabel* toggle_label = TrapShackUi::MakeLabel("Fan control", "CardText", card);
    enable_toggle = new TrapShackToggle(card);
    enable_toggle->setToolTip("Off hands every fan back to the BIOS");

    connect(enable_toggle, &QAbstractButton::toggled, this, [this](bool on)
    {
        QJsonObject command;
        command["cmd"]     = QString("set");
        command["enabled"] = on;
        client->Send(command);
    });

    title_row->addWidget(toggle_label, 0, Qt::AlignVCenter);
    title_row->addSpacing(8);
    title_row->addWidget(enable_toggle, 0, Qt::AlignVCenter);
    layout->addLayout(title_row);

    QGridLayout* grid = new QGridLayout();
    grid->setSpacing(12);

    preset_buttons = new QButtonGroup(this);
    preset_buttons->setExclusive(true);

    int column = 0;

    for(const PresetInfo& info : PRESETS)
    {
        PresetTile* tile = new PresetTile(info, card);
        QString     key  = info.key;

        preset_buttons->addButton(tile);
        grid->addWidget(tile, 0, column++);

        connect(tile, &QAbstractButton::clicked, this, [this, key]() { SendPreset(key); });
    }

    layout->addLayout(grid);

    mode_note = TrapShackUi::MakeLabel("", "Hint", card);
    mode_note->setWordWrap(true);
    layout->addWidget(mode_note);

    /*-----------------------------------------------------*\
    | RPM sync                                              |
    \*-----------------------------------------------------*/
    layout->addWidget(TrapShackUi::MakeDivider(card));

    QHBoxLayout* sync_row   = new QHBoxLayout();
    QVBoxLayout* sync_texts = new QVBoxLayout();
    sync_texts->setSpacing(3);
    sync_texts->addWidget(TrapShackUi::MakeLabel("Match fan speeds", "CardTitle", card));

    QLabel* sync_text = TrapShackUi::MakeLabel("Case fans spin at the same real RPM, whatever they're plugged into "
                                               "(motherboard, Lian Li or Corsair). Faster fans slow down to match the slowest, so it's never louder.", "CardText", card);
    sync_text->setWordWrap(true);
    sync_texts->addWidget(sync_text);

    sync_toggle = new TrapShackToggle(card);
    connect(sync_toggle, &QAbstractButton::toggled, this, [this](bool on)
    {
        QJsonObject command;
        command["cmd"]      = QString("set");
        command["sync_rpm"] = on;
        client->Send(command);
    });

    sync_row->addLayout(sync_texts, 1);
    sync_row->addSpacing(16);
    sync_row->addWidget(sync_toggle, 0, Qt::AlignVCenter);
    layout->addLayout(sync_row);

    return(card);
}

QWidget* TrapShackFansPage::BuildTemperatureCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 20, 24, 22);
    layout->setSpacing(14);

    layout->addWidget(TrapShackUi::MakeLabel("Temperatures", "GroupTitle", card));

    QHBoxLayout* stats = new QHBoxLayout();
    stats->setSpacing(40);

    auto make_stat = [card](const QString& title, QLabel** value, QLabel** name, QWidget** gauge)
    {
        QVBoxLayout* column = new QVBoxLayout();
        column->setSpacing(4);
        column->addWidget(TrapShackUi::MakeSectionLabel(title, card));

        *value = TrapShackUi::MakeLabel("--", "HeroTitle", card);
        *name  = TrapShackUi::MakeLabel("", "Hint", card);

        MeterBar* bar = new MeterBar(0, card);
        *gauge = bar;

        column->addWidget(*value);
        column->addSpacing(2);
        column->addWidget(bar);
        column->addSpacing(2);
        column->addWidget(*name);
        return(column);
    };

    stats->setSpacing(48);
    stats->addLayout(make_stat("CPU", &cpu_value, &cpu_name, &cpu_gauge), 1);
    stats->addLayout(make_stat("GPU", &gpu_value, &gpu_name, &gpu_gauge), 1);
    layout->addLayout(stats);

    hot_banner = new QFrame(card);
    hot_banner->setObjectName("Banner");
    QHBoxLayout* banner_layout = new QHBoxLayout(hot_banner);
    banner_layout->setContentsMargins(14, 10, 14, 10);
    QLabel* banner_text = TrapShackUi::MakeLabel("Running hot: every fan is at full speed until things cool down.", "CardText", hot_banner);
    banner_text->setWordWrap(true);
    banner_layout->addWidget(banner_text);
    hot_banner->setVisible(false);
    layout->addWidget(hot_banner);

    return(card);
}

QWidget* TrapShackFansPage::BuildFansCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 20, 24, 18);
    layout->setSpacing(4);

    QHBoxLayout* title_row = new QHBoxLayout();
    fans_hint = TrapShackUi::MakeLabel("", "Hint", card);
    title_row->addWidget(TrapShackUi::MakeLabel("Fans", "GroupTitle", card));
    title_row->addStretch(1);
    title_row->addWidget(fans_hint, 0, Qt::AlignVCenter);
    layout->addLayout(title_row);

    QWidget* rows_host = new QWidget(card);
    rows_layout = new QVBoxLayout(rows_host);
    rows_layout->setContentsMargins(0, 4, 0, 0);
    rows_layout->setSpacing(0);
    layout->addWidget(rows_host);

    fans_empty = TrapShackUi::MakeLabel("", "CardText", card);
    fans_empty->setWordWrap(true);
    fans_empty->setVisible(false);
    layout->addWidget(fans_empty);

    unused_check = new QCheckBox("Show headers with nothing plugged in", card);
    unused_check->setCursor(Qt::PointingHandCursor);
    connect(unused_check, &QCheckBox::toggled, this, [this](bool on) { show_unused = on; onPoll(); });
    layout->addSpacing(8);
    layout->addWidget(unused_check, 0, Qt::AlignLeft);

    return(card);
}

/*---------------------------------------------------------*\
| Polling, only while the page is on screen                 |
\*---------------------------------------------------------*/
void TrapShackFansPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    misses = 0;
    onPoll();
    poll_timer.start();
}

void TrapShackFansPage::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    poll_timer.stop();
}

void TrapShackFansPage::onPoll()
{
    /*-----------------------------------------------------*\
    | Screenshot runs have no fans: show a sample set       |
    \*-----------------------------------------------------*/
    if(TrapShackSmokeTest::Enabled())
    {
        QJsonArray fans;
        auto add = [&fans](const char* id, const char* name, const char* hw, double rpm, double percent, bool gpu, const char* role, const char* source, const char* preset = "balanced", const QJsonArray& shape = QJsonArray())
        {
            QJsonObject fan;
            fan["id"] = id; fan["name"] = name; fan["auto_name"] = name; fan["hardware"] = hw;
            fan["gpu"] = gpu; fan["rpm"] = rpm; fan["has_rpm"] = true; fan["percent"] = percent; fan["target"] = percent;
            fan["software"] = !gpu; fan["ever_spun"] = true; fan["mode"] = "preset"; fan["source"] = source; fan["preset"] = preset;
            const QString what = role;
            const bool    part = what == "pump" || what == "vrm";
            fan["pump"] = what == "pump"; fan["role"] = role; fan["part"] = part; fan["on"] = !gpu; fan["shape"] = shape; fan["level"] = 0;
            fan["plug"] = QString(id).size() == 2 && !gpu; fan["unnamed"] = false; fan["card_auto"] = gpu; fan["synced"] = false; fan["target_rpm"] = -1;
            fan["max_rpm"] = -1; fan["fixed"] = 50; fan["floor"] = what == "pump" ? 50 : part ? 30 : 20;
            fans.append(fan);
        };
        add("s1", "CPU cooler",   "ITE IT8696E",            1240, 38, false, "radiator", "cpu");
        add("s2", "Front intake", "ITE IT8696E",             912, 34, false, "fans", "max");
        add("s3", "Rear exhaust", "ITE IT8696E",             887, 34, false, "fans", "max");
        add("0b05-1bcb-sample:pump", "Pump",      "ASUS ROG Ryujin III Extreme", 2100, 50, false, "pump", "liquid", "quiet", { QJsonArray { 40, 50 }, QJsonArray { 45, 100 } });
        add("0b05-1bcb-sample:fan",  "VRM Fan", "ASUS ROG Ryujin III Extreme", 1240, 30, false, "vrm", "cpu", "quiet", { QJsonArray { 55, 30 }, QJsonArray { 75, 40 }, QJsonArray { 85, 65 }, QJsonArray { 95, 100 } });
        add("s5", "Top fans",     "Lian Li UNI HUB AL",      905, 34, false, "fans", "max");
        add("s6", "GPU Fan 1",    "NVIDIA GeForce RTX 5080",   0,  0, true,  "fans", "gpu");

        QJsonObject status;
        status["ok"] = true; status["ready"] = true; status["enabled"] = true; status["preset"] = "balanced";
        status["sync_rpm"] = false; status["cpu"] = 52.0; status["gpu"] = 41.0; status["cpu_load"] = 23.0; status["cpu_power"] = 74.0; status["gpu_power"] = 318.0; status["gpu_load"] = 97.0; status["liquid"] = 31.4;
        status["cpu_name"] = "AMD Ryzen 7 9800X3D"; status["gpu_name"] = "NVIDIA GeForce RTX 5080";
        status["fans"] = fans;
        onReply(status);
        return;
    }

#ifdef _WIN32
    if(!window->IsServiceMode())
    {
        ShowUnavailable("Fan Control runs in the background service",
                        "Turn on the background service so TrapShack can control your fans, and keep them under control with the app closed.",
                        "Turn On Service", ACTION_TURN_ON_SERVICE);
        return;
    }

    if(window->ServiceOutdated())
    {
        ShowUnavailable("Update the background service",
                        "Your background service is from an older version that doesn't include Fan Control yet.",
                        "Update Now", ACTION_UPDATE_SERVICE);
        return;
    }

    client->RequestStatus();
#else
    ShowUnavailable("Fan Control is for Windows", "Fan control is available in the Windows version of TrapShack RGB.", QString(), ACTION_NONE);
#endif
}

void TrapShackFansPage::onUnreachable()
{
    misses++;

#ifdef _WIN32
    /*-----------------------------------------------------*\
    | The background service was stopped (ended in Task     |
    | Manager or Services): start it again. Signed-in users |
    | are allowed to, so there's no permission prompt       |
    \*-----------------------------------------------------*/
    if((misses % 10) == 2)
    {
        TrapShackService::State state = TrapShackService::QueryState();
        if(state == TrapShackService::STATE_STOPPED)
        {
            LOG_INFO("[TrapShack Fans] Background service is stopped, starting it");
            std::thread([]() { TrapShackService::StartAndWait(15000); }).detach();
            ShowUnavailable("Starting Fan Control", "The background service had stopped. Starting it again…", QString(), ACTION_NONE);
            return;
        }
    }
#endif

    if(misses >= 8)
    {
        ShowUnavailable("Fan Control isn't running",
                        "The background service couldn't start TrapShack Fan Control. Try again, or save a Diagnostics folder under Settings, Advanced and send that.",
                        "Try Again", ACTION_RETRY);
    }
}

void TrapShackFansPage::ShowUnavailable(const QString& title, const QString& text, const QString& action, int action_kind)
{
    app_unavailable_title = title;
    app_unavailable_text  = text;
    app_unavailable_action = action;
    unavailable_kind = action_kind;
    emit StatusChanged();

    unavailable_title->setText(title);
    unavailable_text->setText(text);
    unavailable_action->setText(action);
    unavailable_action->setVisible(!action.isEmpty() && !window->ServiceBusy());

    unavailable_card->setVisible(true);
    content->setVisible(false);
}

void TrapShackFansPage::SendCommand(const QJsonObject& command)
{
    restoring.clear();
    client->Send(command);
    PollOnce();
}

/* Nothing to press while Windows is still asking for permission */
QString TrapShackFansPage::UnavailableAction() const
{
    return(window->ServiceBusy() ? QString() : app_unavailable_action);
}

void TrapShackFansPage::FixUnavailable()
{
    switch(unavailable_kind)
    {
        case ACTION_TURN_ON_SERVICE:    window->SetServiceEnabled(true);    break;
        case ACTION_UPDATE_SERVICE:     window->UpdateService();            break;
        case ACTION_RETRY:              misses = 0; onPoll();               break;
        default:                                                            break;
    }
}

void TrapShackFansPage::ShowContent()
{
    app_unavailable_title.clear();
    app_unavailable_text.clear();
    app_unavailable_action.clear();

    unavailable_card->setVisible(false);
    content->setVisible(true);
}

/*---------------------------------------------------------*\
| Commands                                                  |
\*---------------------------------------------------------*/
void TrapShackFansPage::SendPreset(const QString& key)
{
    preset = key;
    restoring.clear();

    QJsonObject command;
    command["cmd"]    = QString("set");
    command["preset"] = key;
    client->Send(command);
}

void TrapShackFansPage::SendFan(const QString& id, const QJsonObject& changes)
{
    restoring.clear();

    QJsonObject fan = changes;
    fan["id"] = id;

    QJsonObject command;
    command["cmd"] = QString("set");
    command["fan"] = fan;
    client->Send(command);
}

/* A status, for the rules in TrapShackFanProfile */
static nlohmann::json ToRules(const QJsonObject& status)
{
    return(nlohmann::json::parse(QJsonDocument(status).toJson(QJsonDocument::Compact).toStdString(), nullptr, false));
}

QByteArray TrapShackFansPage::FansForProfile() const
{
    const nlohmann::json kept = app_unavailable_title.isEmpty() ? TrapShackFanProfile::Keep(ToRules(last_status)) : nlohmann::json();
    return(kept.is_null() ? QByteArray() : QByteArray::fromStdString(kept.dump()));
}

bool TrapShackFansPage::RestoreFans(const QByteArray& kept)
{
    if(!app_unavailable_title.isEmpty() || !TrapShackFanProfile::Running(ToRules(last_status)))
    {
        return(false);
    }

    /* The last status may be from before another change, so the fans are asked first */
    restoring = kept;
    catching_up++;
    client->CatchUp();
    return(true);
}

bool TrapShackFansPage::FansDiffer(const QByteArray& kept) const
{
    /* On their way back to it, or nobody knows how they are */
    if(!restoring.isEmpty() || !app_unavailable_title.isEmpty())
    {
        return(false);
    }

    return(!TrapShackFanProfile::Commands(nlohmann::json::parse(kept.toStdString(), nullptr, false), ToRules(last_status)).empty());
}

void TrapShackFansPage::onCaughtUp(QJsonObject status)
{
    catching_up--;

    /* Another profile was picked meanwhile: its own answer is still to come */
    if(catching_up > 0 || restoring.isEmpty())
    {
        return;
    }

    const nlohmann::json kept = nlohmann::json::parse(restoring.toStdString(), nullptr, false);
    restoring.clear();

    for(const nlohmann::json& command : TrapShackFanProfile::Commands(kept, ToRules(status)))
    {
        client->Send(QJsonDocument::fromJson(QByteArray::fromStdString(command.dump())).object());
    }

    client->RequestStatus();
}

void TrapShackFansPage::Identify(const QString& id)
{
    QJsonObject command;
    command["cmd"] = QString("identify");
    command["id"]  = id;
    client->Send(command);
}

/*---------------------------------------------------------*\
| Status                                                    |
\*---------------------------------------------------------*/
void TrapShackFansPage::RebuildRows(const QJsonArray& fans)
{
    for(FanRow* row : rows)
    {
        row->deleteLater();
    }

    rows.clear();
    row_order.clear();

    QLayoutItem* item;
    while((item = rows_layout->takeAt(0)) != nullptr)
    {
        if(item->widget() != nullptr)
        {
            item->widget()->deleteLater();
        }

        delete item;
    }

    for(const QJsonValue& value : fans)
    {
        QString id  = value.toObject().value("id").toString();
        FanRow* row = new FanRow(this, id, rows_layout->parentWidget());

        rows.insert(id, row);
        row_order.append(id);
        rows_layout->addWidget(row);
    }
}

void TrapShackFansPage::ReadSensors(bool restart)
{
    if(TrapShackSmokeTest::Enabled())
    {
        onReply(SampleSensors());
        return;
    }
    client->Send(QJsonObject { { "cmd", "sensors" }, { "restart", restart } });
}

QJsonObject TrapShackFansPage::SampleSensors()
{
    const auto reading = [](const char* name, const char* unit, const char* heat, double value, double low, double high)
    {
        return(QJsonObject { { "name", name }, { "unit", unit }, { "heat", heat }, { "value", value }, { "low", low }, { "high", high } });
    };
    const auto part = [](const char* kind, const char* name, const QJsonArray& readings)
    {
        return(QJsonObject { { "kind", kind }, { "name", name }, { "readings", readings } });
    };

    return(QJsonObject { { "ok", true }, { "since", (double)QDateTime::currentMSecsSinceEpoch() }, { "parts", QJsonArray {
        part("cpu", "AMD Ryzen 7 9800X3D", { reading("Temperature", "C", "cpu", 52, 41, 78), reading("Hottest Core", "C", "cpu", 49, 38, 74), reading("Load", "%", "", 23, 0, 88), reading("Busiest Core", "%", "", 61, 2, 100),
                                             reading("Fastest Core", "MHz", "", 5225, 3600, 5240), reading("Power", "W", "", 74, 28, 131) }),
        part("gpu", "NVIDIA GeForce RTX 5080", { reading("Temperature", "C", "gpu", 61, 34, 74), reading("Hot Spot", "C", "hotspot", 72, 41, 86), reading("Memory Heat", "C", "vram", 70, 40, 82), reading("Load", "%", "", 97, 0, 100),
                                                 reading("Clock", "MHz", "", 2745, 210, 2820), reading("Power", "W", "", 318, 14, 352), reading("Memory Used", "GB", "", 9.4, 1.1, 11.2) }),
        part("memory", "Memory", { reading("Load", "%", "", 47, 31, 58), reading("In Use", "GB", "", 15.1, 9.8, 18.6) }),
        part("cooling", "Cooling", { reading("Liquid", "C", "liquid", 31.4, 28.1, 36.2), reading("Pump", "RPM", "", 2100, 2050, 2790), reading("VRM Fan", "RPM", "", 1240, 900, 2100), reading("CPU cooler", "RPM", "", 1240, 640, 1500), reading("Front intake", "RPM", "", 912, 510, 1300), reading("Rear exhaust", "RPM", "", 887, 500, 1290) }),
        part("board", "Motherboard", { reading("VRM", "C", "vrm", 51, 38, 63), reading("Chipset", "C", "board", 58, 44, 64), reading("Motherboard", "C", "board", 36, 29, 39) }),
        part("drive", "Samsung SSD 9100 PRO 1TB", { reading("Temperature", "C", "drive", 47, 39, 61) }),
        part("drive", "Corsair MP600 PRO LPX", { reading("Temperature", "C", "drive", 46, 38, 58) }) } } });
}

void TrapShackFansPage::AskDay()
{
    client->Send(QJsonObject { { "cmd", "history" } });
}

void TrapShackFansPage::onReply(QJsonObject status)
{
    if(status.contains("day"))
    {
        emit DayArrived(QString::fromUtf8(QJsonDocument(status.value("day").toArray()).toJson(QJsonDocument::Compact)));
        return;
    }
    if(status.contains("parts"))
    {
        emit SensorsRead(status.toVariantMap());
        return;
    }
    if(!status.value("ok").toBool(false) || !status.contains("fans"))
    {
        return;
    }
    last_status = status;

    misses = 0;

    /*-----------------------------------------------------*\
    | The first scan of the sensors takes a few seconds     |
    \*-----------------------------------------------------*/
    if(!status.value("ready").toBool(true))
    {
        ShowUnavailable("Starting Fan Control", "Looking for your fans and temperature sensors…", QString(), ACTION_NONE);
        return;
    }

    ShowContent();

    enabled = status.value("enabled").toBool(true);
    preset  = status.value("preset").toString("balanced");

    enable_toggle->blockSignals(true);
    enable_toggle->setChecked(enabled);
    enable_toggle->blockSignals(false);

    sync_toggle->blockSignals(true);
    sync_toggle->setChecked(status.value("sync_rpm").toBool(false));
    sync_toggle->blockSignals(false);
    sync_toggle->setEnabled(enabled);

    /*-----------------------------------------------------*\
    | Picking a preset turns fan control on. While it's off |
    | (BIOS control) no preset is shown as selected.        |
    \*-----------------------------------------------------*/
    if(!enabled && (preset_buttons->checkedButton() != nullptr))
    {
        preset_buttons->setExclusive(false);
        preset_buttons->checkedButton()->setChecked(false);
        preset_buttons->setExclusive(true);
    }

    for(QAbstractButton* button : preset_buttons->buttons())
    {
        PresetTile* tile = static_cast<PresetTile*>(button);

        if(enabled && (tile->Key() == preset))
        {
            tile->setChecked(true);
        }
    }

    if(!enabled)
    {
        mode_note->setText("Your BIOS is running the fans. Pick a preset to let TrapShack take over.");
    }
    else if(preset == "custom")
    {
        mode_note->setText("Set each fan below with Adjust: its own curve, a fixed speed, or the BIOS.");
    }
    else if(preset == "full")
    {
        mode_note->setText("Every fan runs flat out, except the graphics card, which keeps its own. Loud, but as cool as it gets.");
    }
    else
    {
        mode_note->setText((preset == "performance")
            ? QString("Case fans follow whichever runs hotter, the CPU or the graphics card. The graphics card keeps control of its own fans. Pumps and VRM fans have settings of their own.")
            : QString("Case fans follow whichever runs hotter, the CPU or the graphics card. The graphics card keeps control of its own fans, so they can rest at idle. Pumps and VRM fans have settings of their own."));
    }

    /*-----------------------------------------------------*\
    | Temperatures                                          |
    \*-----------------------------------------------------*/
    cpu_temp = status.value("cpu").isNull() ? -1.0 : status.value("cpu").toDouble(-1.0);
    gpu_temp = status.value("gpu").isNull() ? -1.0 : status.value("gpu").toDouble(-1.0);
    double liquid_temp = status.value("liquid").toDouble(-1.0);


    cpu_value->setText((cpu_temp >= 0) ? QString("%1°C").arg(qRound(cpu_temp)) : QString("--"));
    gpu_value->setText((gpu_temp >= 0) ? QString("%1°C").arg(qRound(gpu_temp)) : QString("--"));

    /*-----------------------------------------------------*\
    | Gauges run 25 to 95 C, coloured by how warm it is     |
    \*-----------------------------------------------------*/
    static_cast<MeterBar*>(cpu_gauge)->SetValue(cpu_temp >= 0 ? (cpu_temp - 25.0) / 70.0 : 0.0, TemperatureColor("cpu", cpu_temp));
    static_cast<MeterBar*>(gpu_gauge)->SetValue(gpu_temp >= 0 ? (gpu_temp - 25.0) / 70.0 : 0.0, TemperatureColor("gpu", gpu_temp));
    cpu_name->setText(status.value("cpu_name").toString());
    gpu_name->setText(status.value("gpu_name").toString());
    hot_banner->setVisible(status.value("critical").toBool(false));

    /*-----------------------------------------------------*\
    | Fans                                                  |
    \*-----------------------------------------------------*/
    QJsonArray  fans = status.value("fans").toArray();
    QStringList ids;

    for(const QJsonValue& value : fans)
    {
        ids.append(value.toObject().value("id").toString());
    }

    if(ids != row_order)
    {
        RebuildRows(fans);
    }

    int shown  = 0;
    int hidden = 0;

    for(const QJsonValue& value : fans)
    {
        QJsonObject fan     = value.toObject();
        FanRow*     row     = rows.value(fan.value("id").toString(), nullptr);

        if(row == nullptr)
        {
            continue;
        }

        /*-------------------------------------------------*\
        | Headers with nothing plugged in read 0 RPM and    |
        | never spin. GPU fans may rest at 0 RPM, and fans  |
        | without a speed sensor can't tell, so they show.  |
        \*-------------------------------------------------*/
        bool connected = fan.value("gpu").toBool() || !fan.value("has_rpm").toBool() || (fan.value("rpm").toDouble() > 0)
                      || fan.value("ever_spun").toBool(true);
        bool visible   = connected || show_unused;

        row->setVisible(visible);
        (visible ? shown : hidden)++;

        if(visible && !row->IsBusy())
        {
            row->Update(fan, preset, enabled, cpu_temp, gpu_temp, liquid_temp, status.value("vrm").toDouble(-1.0));
        }
    }

    fans_hint->setText(fans.isEmpty() ? QString() : QString("%1 fan%2").arg(shown).arg(shown == 1 ? QString() : QString("s")));
    unused_check->setVisible(hidden > 0 || show_unused);

    QString error = status.value("error").toString();
    fans_empty->setVisible(fans.isEmpty());
    fans_empty->setText(error.isEmpty() ? QString("No controllable fans found yet.") : error);

    emit StatusChanged();
}
