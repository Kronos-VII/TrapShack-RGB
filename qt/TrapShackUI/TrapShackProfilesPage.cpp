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
#include <QTimer>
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
        QColor      second = Qt::transparent;       /* transparent: the effect runs in one color */
    };

    const QuickLook QUICK_LOOKS[] =
    {
        { "Crimson",      EFFECT_STATIC,    QColor(0xFF, 0x00, 0x00), 100, 50 },
        { "Ice",          EFFECT_STATIC,    QColor(0x00, 0x80, 0xFF), 100, 50 },
        { "Toxic",        EFFECT_BREATHING, QColor(0x00, 0xFF, 0x00), 100, 45 },
        { "Purple Haze",  EFFECT_WAVE,      QColor(0x80, 0x00, 0xFF), 100, 35 },
        { "Rainbow",      EFFECT_RAINBOW,   QColor(0xFF, 0x00, 0x00), 100, 50 },
        { "Aurora",       EFFECT_AURORA,    QColor(0xFF, 0x00, 0x00), 100, 40 },
        { "Fire",         EFFECT_FIRE,      QColor(0xFF, 0x00, 0x00), 100, 50 },
        { "Ocean",        EFFECT_OCEAN,     QColor(0xFF, 0x00, 0x00), 100, 40 },
        { "Neon",         EFFECT_NEON,      QColor(0xFF, 0x00, 0x00), 100, 45 },
        { "Sunset",       EFFECT_SUNSET,    QColor(0xFF, 0x00, 0x00), 100, 35 },
        { "Galaxy",       EFFECT_GALAXY,    QColor(0xFF, 0x00, 0x00), 100, 40 },
        { "Dark Matter",  EFFECT_DARK_MATTER, QColor(0xFF, 0x00, 0x00), 100, 35 },
        { "Arctic",       EFFECT_ARCTIC,    QColor(0xFF, 0x00, 0x00), 100, 40 },
        { "Forest",       EFFECT_FOREST,    QColor(0xFF, 0x00, 0x00), 100, 40 },
        { "Candy",        EFFECT_CANDY,     QColor(0xFF, 0x00, 0x00), 100, 35 },
        { "Warm White",   EFFECT_STATIC,    QColor(0xFF, 0xA0, 0x40),  80, 50 },
        { "Fire & Ice",   EFFECT_WAVE,      QColor(0xFF, 0x18, 0x00), 100, 40, QColor(0x00, 0x60, 0xFF) },
        { "Vapor",        EFFECT_GRADIENT,  QColor(0xFF, 0x00, 0xC8), 100, 35, QColor(0x00, 0xD0, 0xFF) },
        { "Royal",        EFFECT_STARLIGHT, QColor(0xFF, 0xB0, 0x00), 100, 40, QColor(0x50, 0x00, 0xC0) },
        { "Lagoon",       EFFECT_RIPPLE,    QColor(0x00, 0xFF, 0xA0), 100, 40, QColor(0x00, 0x30, 0xFF) },
    };

    /*-----------------------------------------------------*\
    | Tile: a still swatch of the look, its name below.     |
    | Painted once; hovering brings it to life.             |
    \*-----------------------------------------------------*/
    class LookTile : public QAbstractButton
    {
    public:
        LookTile(const QuickLook& look_ref, QWidget* parent) : QAbstractButton(parent), look(look_ref)
        {
            setCursor(Qt::PointingHandCursor);
            setToolTip(QString("Apply %1 to every device").arg(look.name));
            setMinimumSize(120, 104);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

            timer.setInterval(33);
            QObject::connect(&timer, &QTimer::timeout, this, [this]() { update(); });
        }

        QSize sizeHint() const override { return(QSize(160, 104)); }

    protected:
        void enterEvent(QEnterEvent_t* event) override
        {
            hovered = true;
            if(TrapShackGlowPreview::IsAnimated(look.effect)) { timer.start(); }
            update();
            QAbstractButton::enterEvent(event);
        }

        void leaveEvent(QEvent* event) override
        {
            hovered = false;
            timer.stop();
            update();
            QAbstractButton::leaveEvent(event);
        }

        void hideEvent(QHideEvent* event) override
        {
            timer.stop();
            QAbstractButton::hideEvent(event);
        }

        void paintEvent(QPaintEvent*) override
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing, true);

            QRectF area = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);

            painter.setPen(QPen(hovered ? QColor(0x34, 0x34, 0x3D) : QColor(0x26, 0x26, 0x2D), 1.0));
            painter.setBrush(hovered ? QColor(0x1F, 0x1F, 0x25) : QColor(0x17, 0x17, 0x1C));
            painter.drawRoundedRect(area, 14.0, 14.0);

            QRectF swatch(area.left() + 8.0, area.top() + 8.0, area.width() - 16.0, area.height() - 44.0);
            double t = timer.isActive() ? TrapShackGlowPreview::Now() : TrapShackGlowPreview::PosterTime(look.effect);

            TrapShackGlowPreview::Paint(painter, swatch, 10.0, look.effect, look.color, look.brightness, look.speed, t, look.second);

            painter.setPen(TrapShackTheme::TextPrimary());
            painter.setFont(TrapShackTheme::UiFont(9.75, 600));
            painter.drawText(QRectF(area.left() + 12.0, swatch.bottom() + 6.0, area.width() - 24.0, 24.0), Qt::AlignLeft | Qt::AlignVCenter, look.name);
        }

    private:
        QuickLook   look;
        bool        hovered = false;
        QTimer      timer;
    };
}

TrapShackProfilesPage::TrapShackProfilesPage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;

    QVBoxLayout* body = TrapShackUi::MakeScrollPage(this);

    TrapShackUi::MakePageHeader(body, "Looks",
        "Save a look and switch to it in one click. Whatever you apply last is what your PC shows at startup.");

    /*-----------------------------------------------------*\
    | Quick looks                                           |
    \*-----------------------------------------------------*/
    QFrame*         looks_card   = TrapShackUi::MakeCard(this);
    QVBoxLayout*    looks_layout = new QVBoxLayout(looks_card);
    QGridLayout*    looks_grid   = new QGridLayout();

    looks_layout->setContentsMargins(24, 22, 24, 24);
    looks_layout->setSpacing(14);
    looks_layout->addWidget(TrapShackUi::MakeCardHeading("Quick looks", looks_card));

    looks_grid->setHorizontalSpacing(12);
    looks_grid->setVerticalSpacing(12);

    int look_index = 0;
    for(const QuickLook& quick : QUICK_LOOKS)
    {
        LookTile* tile = new LookTile(quick, looks_card);

        connect(tile, &QAbstractButton::clicked, this, [this, look_index]() { ApplyQuickLook(look_index); });

        looks_grid->addWidget(tile, look_index / 4, look_index % 4);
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

    save_layout->addWidget(TrapShackUi::MakeCardHeading("Save current look", save_card));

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
    list_outer->addWidget(TrapShackUi::MakeCardHeading("Saved looks", list_card));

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

QVariantList TrapShackProfilesPage::QuickLooks()
{
    QVariantList list;

    for(const QuickLook& quick : QUICK_LOOKS)
    {
        QVariantMap item;
        item["name"]       = QString(quick.name);
        item["effect"]     = quick.effect;
        item["color"]      = quick.color;
        item["uses_color"] = TrapShackLighting::Effect(quick.effect).uses_color;
        item["brightness"] = quick.brightness;
        item["speed"]      = quick.speed;
        item["second"]     = quick.second;
        list.append(item);
    }

    return(list);
}

void TrapShackProfilesPage::ApplyQuickLook(int index)
{
    if(index < 0 || index >= (int)(sizeof(QUICK_LOOKS) / sizeof(QUICK_LOOKS[0])))
    {
        return;
    }

    const QuickLook& quick = QUICK_LOOKS[index];

    QVariantMap look;
    look["effect"]      = QString::fromStdString(TrapShackLighting::Effect(quick.effect).key);
    look["color"]       = quick.color.name();
    look["brightness"]  = quick.brightness;
    look["speed"]       = quick.speed;
    look["second"]      = quick.second.alpha() > 0 ? quick.second.name() : QString();

    window->LightingPage()->ApplyLook(look);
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
            /*---------------------------------------------*\
            | deleteLater: this can run from a row's own    |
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
