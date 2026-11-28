/*---------------------------------------------------------*\
| TrapShackProfilesPage.cpp                                 |
|                                                           |
|   Save looks and switch between them in one click         |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackProfilesPage.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"
#include "TrapShackLightingPage.h"

#include <QAbstractButton>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRadialGradient>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

static QLabel* MakePill(const QString& text, bool accent, QWidget* parent)
{
    QLabel* pill  = new QLabel(text, parent);
    QColor  color = accent ? TrapShackTheme::Get()->Accent() : TrapShackTheme::TextSecondary();

    pill->setStyleSheet(QString("QLabel { background: rgba(%1, %2, %3, 0.16); color: %4; border-radius: 9px;"
                                " padding: 2px 9px; font-size: 11px; font-weight: 600; }")
                        .arg(color.red()).arg(color.green()).arg(color.blue())
                        .arg(accent ? TrapShackTheme::Get()->AccentHover().name() : TrapShackTheme::TextSecondary().name()));

    return(pill);
}


/*---------------------------------------------------------*\
| One-click preset looks                                    |
\*---------------------------------------------------------*/
namespace
{
    struct QuickLook
    {
        const char* name;
        int         effect;
        QColor      color;
        int         brightness;
        int         speed;
    };

    const QuickLook QUICK_LOOKS[] =
    {
        { "Crimson",      EFFECT_STATIC,    QColor(0xFF, 0x00, 0x00), 100, 50 },
        { "Ice",          EFFECT_STATIC,    QColor(0x00, 0x80, 0xFF), 100, 50 },
        { "Toxic",        EFFECT_BREATHING, QColor(0x00, 0xFF, 0x00), 100, 45 },
        { "Purple Haze",  EFFECT_BREATHING, QColor(0x80, 0x00, 0xFF), 100, 35 },
        { "Rainbow",      EFFECT_RAINBOW,   QColor(0xFF, 0x00, 0x00), 100, 50 },
        { "Color Cycle",  EFFECT_SPECTRUM,  QColor(0xFF, 0x00, 0x00), 100, 40 },
        { "Comet",        EFFECT_COMET,     QColor(0xFF, 0x00, 0x00), 100, 55 },
        { "Starfield",    EFFECT_STARLIGHT, QColor(0xFF, 0xFF, 0xFF), 100, 40 },
        { "Warm White",   EFFECT_STATIC,    QColor(0xFF, 0xA0, 0x40),  80, 50 },
        { "Stealth",      EFFECT_OFF,       QColor(0x00, 0x00, 0x00), 100, 50 },
    };

    /*-----------------------------------------------------*\
    | Tile: name over a still strip of LEDs, painted once   |
    \*-----------------------------------------------------*/
    class LookTile : public QAbstractButton
    {
    public:
        LookTile(const QuickLook& look_ref, QWidget* parent) : QAbstractButton(parent), look(look_ref)
        {
            setCursor(Qt::PointingHandCursor);
            setToolTip(QString("Apply %1 to every device").arg(look.name));
            setMinimumSize(150, 84);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        }

        QSize sizeHint() const override { return(QSize(170, 84)); }

    protected:
        void enterEvent(QEnterEvent_t* event) override { hovered = true;  update(); QAbstractButton::enterEvent(event); }
        void leaveEvent(QEvent* event) override        { hovered = false; update(); QAbstractButton::leaveEvent(event); }

        void paintEvent(QPaintEvent*) override
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing, true);

            QRectF area = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

            QPainterPath shape;
            shape.addRoundedRect(area, 14.0, 14.0);

            painter.fillPath(shape, hovered ? TrapShackTheme::SurfaceHover() : TrapShackTheme::SurfaceRaised());

            /*---------------------------------------------*\
            | Still frame of the effect                     |
            \*---------------------------------------------*/
            const int    leds   = 12;
            const double margin = 16.0;
            const double y      = area.bottom() - 20.0;
            const double step   = (area.width() - margin * 2.0) / (leds - 1);

            painter.save();
            painter.setClipPath(shape);
            painter.setPen(Qt::NoPen);

            for(int i = 0; i < leds; i++)
            {
                QColor  c = TrapShackGlowPreview::LedColor(look.effect, look.color, look.brightness, look.speed, i / double(leds - 1), 1.35);
                QPointF centre(area.left() + margin + step * i, y);

                QRadialGradient halo(centre, 11.0);
                QColor h0 = c; h0.setAlpha(140);
                QColor h1 = c; h1.setAlpha(0);
                halo.setColorAt(0.0, h0);
                halo.setColorAt(1.0, h1);
                painter.setBrush(halo);
                painter.drawEllipse(centre, 11.0, 11.0);

                bool lit = (c.red() + c.green() + c.blue()) > 30;
                painter.setBrush(lit ? c.lighter(130) : QColor(0x24, 0x24, 0x2B));
                painter.drawEllipse(centre, 3.4, 3.4);
            }

            painter.restore();

            painter.setPen(TrapShackTheme::TextPrimary());
            painter.setFont(TrapShackTheme::UiFont(10.5, 600));
            painter.drawText(area.adjusted(16.0, 12.0, -12.0, 0.0), Qt::AlignLeft | Qt::AlignTop, look.name);

            painter.setPen(QPen(hovered ? TrapShackTheme::Get()->Accent() : QColor(255, 255, 255, 20), 1.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(area, 14.0, 14.0);
        }

    private:
        QuickLook   look;
        bool        hovered = false;
    };
}

TrapShackProfilesPage::TrapShackProfilesPage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;

    QVBoxLayout* body = TrapShackUi::MakeScrollPage(this);

    TrapShackUi::MakePageHeader(body, "Profiles",
        "Save a look and switch to it in one click. Whatever you apply last is what your PC shows at startup.");

    /*-----------------------------------------------------*\
    | Quick looks                                           |
    \*-----------------------------------------------------*/
    QFrame*         looks_card   = TrapShackUi::MakeCard(this);
    QVBoxLayout*    looks_layout = new QVBoxLayout(looks_card);
    QGridLayout*    looks_grid   = new QGridLayout();

    looks_layout->setContentsMargins(24, 22, 24, 24);
    looks_layout->setSpacing(14);
    looks_layout->addWidget(TrapShackUi::MakeSectionLabel("Quick looks", looks_card));

    looks_grid->setHorizontalSpacing(12);
    looks_grid->setVerticalSpacing(12);

    int look_index = 0;
    for(const QuickLook& quick : QUICK_LOOKS)
    {
        LookTile* tile = new LookTile(quick, looks_card);

        connect(tile, &QAbstractButton::clicked, this, [this, quick]()
        {
            QVariantMap look;
            look["effect"]      = QString::fromStdString(TrapShackLighting::Effect(quick.effect).key);
            look["color"]       = quick.color.name();
            look["brightness"]  = quick.brightness;
            look["speed"]       = quick.speed;

            window->LightingPage()->ApplyLook(look);
        });

        looks_grid->addWidget(tile, look_index / 5, look_index % 5);
        look_index++;
    }

    looks_layout->addLayout(looks_grid);
    body->addWidget(looks_card);

    /*-----------------------------------------------------*\
    | Save card                                             |
    \*-----------------------------------------------------*/
    QFrame*         save_card   = TrapShackUi::MakeCard(this);
    QVBoxLayout*    save_layout = new QVBoxLayout(save_card);

    save_layout->setContentsMargins(24, 22, 24, 22);
    save_layout->setSpacing(12);

    save_layout->addWidget(TrapShackUi::MakeSectionLabel("Save current look", save_card));

    QHBoxLayout*    save_row    = new QHBoxLayout();
    QPushButton*    save_button = new QPushButton("Save", save_card);

    name_edit = new QLineEdit(save_card);
    name_edit->setPlaceholderText("Name this look, for example Gaming or Night");
    name_edit->setMaxLength(48);

    TrapShackUi::SetVariant(save_button, "primary");
    save_button->setCursor(Qt::PointingHandCursor);
    save_button->setMinimumWidth(110);

    connect(save_button, &QPushButton::clicked,      this, &TrapShackProfilesPage::onSaveClicked);
    connect(name_edit,   &QLineEdit::returnPressed,  this, &TrapShackProfilesPage::onSaveClicked);

    save_row->setSpacing(12);
    save_row->addWidget(name_edit, 1);
    save_row->addWidget(save_button);
    save_layout->addLayout(save_row);

    error_label = TrapShackUi::MakeLabel("", "Hint", save_card);
    error_label->setStyleSheet(QString("color: %1;").arg(TrapShackTheme::Warning().name()));
    error_label->setVisible(false);
    save_layout->addWidget(error_label);

    body->addWidget(save_card);

    /*-----------------------------------------------------*\
    | Saved looks                                           |
    \*-----------------------------------------------------*/
    QFrame*         list_card   = TrapShackUi::MakeCard(this);
    QVBoxLayout*    list_outer  = new QVBoxLayout(list_card);

    list_outer->setContentsMargins(24, 22, 24, 14);
    list_outer->setSpacing(6);
    list_outer->addWidget(TrapShackUi::MakeSectionLabel("Saved looks", list_card));

    list_host   = new QWidget(list_card);
    list_layout = new QVBoxLayout(list_host);
    list_layout->setContentsMargins(0, 4, 0, 0);
    list_layout->setSpacing(0);
    list_outer->addWidget(list_host);

    empty_label = TrapShackUi::MakeLabel("No saved looks yet. Set up your lighting, give it a name above and press Save.", "CardText", list_card);
    empty_label->setWordWrap(true);
    empty_label->setContentsMargins(0, 8, 0, 10);
    list_outer->addWidget(empty_label);

    body->addWidget(list_card);
    body->addStretch(1);

    connect(window, &TrapShackWindow::ProfilesChanged, this, &TrapShackProfilesPage::RebuildList);
    connect(TrapShackTheme::Get(), &TrapShackTheme::AccentChanged, this, &TrapShackProfilesPage::RebuildList);

    RebuildList();
}

QWidget* TrapShackProfilesPage::BuildRow(const QString& name, bool active, bool at_startup)
{
    QWidget*        row     = new QWidget(list_host);
    QHBoxLayout*    layout  = new QHBoxLayout(row);

    layout->setContentsMargins(0, 12, 0, 12);
    layout->setSpacing(10);

    QLabel* title = TrapShackUi::MakeLabel(name, "CardTitle", row);
    layout->addWidget(title);

    if(active)
    {
        layout->addWidget(MakePill("On now", true, row));
    }

    if(at_startup)
    {
        layout->addWidget(MakePill("At startup", false, row));
    }

    layout->addStretch(1);

    QPushButton* apply  = new QPushButton(active ? "Applied" : "Apply", row);
    QPushButton* remove = new QPushButton("Delete", row);

    apply->setCursor(Qt::PointingHandCursor);
    remove->setCursor(Qt::PointingHandCursor);
    apply->setMinimumWidth(96);

    TrapShackUi::SetVariant(apply,  active ? "ghost" : "primary");
    TrapShackUi::SetVariant(remove, "danger");

    std::string profile = name.toStdString();

    connect(apply, &QPushButton::clicked, this, [this, profile]()
    {
        window->ApplyProfile(profile);
    });

    connect(remove, &QPushButton::clicked, this, [this, profile, name]()
    {
        QMessageBox::StandardButton reply = QMessageBox::question(this, "Delete profile",
            QString("Delete \"%1\"? This can't be undone.").arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

        if(reply == QMessageBox::Yes)
        {
            window->DeleteProfile(profile);
        }
    });

    layout->addWidget(apply);
    layout->addWidget(remove);

    return(row);
}

void TrapShackProfilesPage::RebuildList()
{
    QLayoutItem* item;

    while((item = list_layout->takeAt(0)) != nullptr)
    {
        if(item->widget() != nullptr)
        {
            /*---------------------------------------------*            | deleteLater: this can run from a row's own    |
            | button click                                  |
            \*---------------------------------------------*/
            item->widget()->hide();
            item->widget()->deleteLater();
        }

        delete item;
    }

    std::vector<std::string>    profiles    = window->UserProfiles();
    std::string                 active      = window->ActiveProfile();
    std::string                 startup     = window->StartupProfile();

    for(std::size_t index = 0; index < profiles.size(); index++)
    {
        if(index > 0)
        {
            list_layout->addWidget(TrapShackUi::MakeDivider(list_host));
        }

        list_layout->addWidget(BuildRow(QString::fromStdString(profiles[index]), profiles[index] == active, profiles[index] == startup));
    }

    empty_label->setVisible(profiles.empty());
}

void TrapShackProfilesPage::onSaveClicked()
{
    QString error;
    QString name = name_edit->text().trimmed();

    if(window->SaveCurrentAsProfile(name.toStdString(), &error))
    {
        name_edit->clear();
        error_label->setVisible(false);
    }
    else
    {
        error_label->setText(error);
        error_label->setVisible(true);
    }
}
