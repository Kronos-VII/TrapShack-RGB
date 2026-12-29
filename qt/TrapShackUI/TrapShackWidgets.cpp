/*---------------------------------------------------------*\
| TrapShackWidgets.cpp                                      |
|                                                           |
|   Small custom-painted controls used across the           |
|   TrapShack RGB interface                                 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackWidgets.h"
#include <QEasingCurve>
#include "TrapShackGlowPreview.h"
#include "TrapShackTheme.h"
#include "TrapShackLighting.h"
#include "TrapShackRGBFont.h"

#include <QConicalGradient>
#include <QDialog>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QFontMetrics>
#include <QLinearGradient>
#include <QPushButton>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QStyle>

/*---------------------------------------------------------*\
| Helpers                                                   |
\*---------------------------------------------------------*/
namespace TrapShackUi
{
QString WordmarkMarkup(int pixel_size)
{
    return(QString("<span style=\"font-family:'%1'; font-size:%2px; font-weight:600; color:%3;\">TrapShack</span>"
                   "<span style=\"font-family:'%1'; font-size:%2px; font-weight:600; color:%4;\">&nbsp;RGB</span>")
           .arg(TrapShackTheme::DisplayFontFamily())
           .arg(pixel_size)
           .arg(TrapShackTheme::TextPrimary().name(), TrapShackTheme::Get()->Accent().name()));
}


QFrame* MakeCard(QWidget* parent)
{
    QFrame* card = new QFrame(parent);
    card->setObjectName("Card");
    card->setFrameShape(QFrame::NoFrame);
    return(card);
}

QLabel* MakeLabel(const QString& text, const char* object_name, QWidget* parent)
{
    QLabel* label = new QLabel(text, parent);
    label->setObjectName(object_name);
    return(label);
}

QLabel* MakeSectionLabel(const QString& text, QWidget* parent)
{
    QLabel* label = new QLabel(text.toUpper(), parent);
    label->setObjectName("SectionLabel");

    QFont font = label->font();
    font.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
    label->setFont(font);

    return(label);
}

QLabel* MakeCardHeading(const QString& text, QWidget* parent)
{
    QLabel* label = new QLabel(text, parent);
    label->setObjectName("GroupTitle");
    return(label);
}

QFrame* MakeDivider(QWidget* parent)
{
    QFrame* divider = new QFrame(parent);
    divider->setObjectName("Divider");
    divider->setFrameShape(QFrame::NoFrame);
    divider->setFixedHeight(1);
    return(divider);
}

QVBoxLayout* MakeGroup(QVBoxLayout* into, const QString& title, QWidget* parent)
{
    into->addWidget(MakeLabel(title, "GroupLabel", parent));

    QFrame*      box    = new QFrame(parent);
    QVBoxLayout* layout = new QVBoxLayout(box);
    box->setObjectName("Group");
    layout->setContentsMargins(18, 14, 14, 14);
    layout->setSpacing(12);
    into->addWidget(box);
    return(layout);
}

void SetVariant(QWidget* widget, const char* variant)
{
    widget->setProperty("variant", QString(variant));
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

/* The two slanted strokes before a title */
class Strokes : public QWidget
{
public:
    explicit Strokes(QWidget* parent) : QWidget(parent) { setFixedSize(29, 23); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(TrapShackTheme::Get()->Accent().lighter(109));

        const qreal high = height();
        for(int i = 0; i < 2; i++)
        {
            const qreal x = i * high * 0.47;
            painter.drawPolygon(QPolygonF({ QPointF(x + high * 0.5, 0), QPointF(x + high * 0.77, 0), QPointF(x + high * 0.27, high), QPointF(x, high) }));
        }
    }
};

QPushButton* FillPanel(QWidget* panel, const QString& title, const QString& note, QWidget* content)
{
    QVBoxLayout* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 13, 0, 8);

    QFrame*      card        = MakeCard(panel);
    QVBoxLayout* card_layout = new QVBoxLayout(card);
    card_layout->setContentsMargins(26, 18, 26, 20);
    card_layout->setSpacing(16);

    QHBoxLayout* header = new QHBoxLayout();
    QPushButton* back   = new QPushButton(QString::fromUtf8("\u2039  Back"), card);
    back->setCursor(Qt::PointingHandCursor);
    header->addWidget(back);
    header->addSpacing(20);
    header->addWidget(new Strokes(card));
    header->addSpacing(12);
    header->addWidget(MakeLabel(title, "PanelTitle", card));
    header->addSpacing(20);

    /* Wraps in a small window rather than pushing at its edge */
    QLabel* aside = MakeLabel(note, "CardText", card);
    aside->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    aside->setWordWrap(true);
    header->addWidget(aside, 1);

    card_layout->addLayout(header);
    card_layout->addWidget(MakeDivider(card));

    content->setParent(card);
    if(QDialog* inner = qobject_cast<QDialog*>(content))
    {
        inner->setWindowFlags(Qt::Widget);
    }
    card_layout->addWidget(content, 1);
    content->show();
    layout->addWidget(card);
    return(back);
}

QPixmap LoadLogo(int logical_size, qreal device_pixel_ratio, bool small_variant)
{
    QPixmap source(small_variant ? ":/images/logo_small.png" : ":/images/logo.png");

    if(source.isNull())
    {
        return(QPixmap());
    }

    int     pixels  = qRound(logical_size * device_pixel_ratio);
    QPixmap scaled  = source.scaled(pixels, pixels, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    scaled.setDevicePixelRatio(device_pixel_ratio);

    return(scaled);
}

QVBoxLayout* MakeScrollPage(QWidget* page)
{
    QVBoxLayout* outer = new QVBoxLayout(page);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    QScrollArea* scroll = new QScrollArea(page);
    scroll->setObjectName("PageScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    QWidget* body = new QWidget(scroll);
    body->setObjectName("PageScrollBody");

    QVBoxLayout* layout = new QVBoxLayout(body);
    layout->setContentsMargins(36, 30, 36, 30);
    layout->setSpacing(20);

    scroll->setWidget(body);
    outer->addWidget(scroll);

    return(layout);
}

QHBoxLayout* MakePageHeader(QVBoxLayout* body, const QString& title, const QString& subtitle)
{
    QWidget*        parent  = body->parentWidget();
    QHBoxLayout*    row     = new QHBoxLayout();
    QVBoxLayout*    texts   = new QVBoxLayout();

    row->setSpacing(16);
    texts->setSpacing(4);

    texts->addWidget(MakeLabel(title, "PageTitle", parent));

    if(!subtitle.isEmpty())
    {
        QLabel* sub = MakeLabel(subtitle, "PageSubtitle", parent);
        sub->setWordWrap(true);
        texts->addWidget(sub);
    }

    row->addLayout(texts, 1);

    body->addLayout(row);
    body->addSpacing(4);

    return(row);
}

}

static QFont IconFont(int pixel_size)
{
    QFont font = TrapShackRGBFont::GetFont();
    font.setPixelSize(pixel_size);
    return(font);
}

namespace TrapShackUi
{
QLabel* MakeIconLabel(int glyph, int pixel_size, QWidget* parent)
{
    QLabel* label = new QLabel(TrapShackRGBFont::icon(glyph), parent);
    label->setFont(IconFont(pixel_size));
    label->setFixedSize(pixel_size + 8, pixel_size + 8);
    label->setAlignment(Qt::AlignCenter);
    return(label);
}

}

/*---------------------------------------------------------*\
| TrapShackToggle                                           |
\*---------------------------------------------------------*/
TrapShackToggle::TrapShackToggle(QWidget* parent) : QAbstractButton(parent)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize TrapShackToggle::sizeHint() const
{
    return(QSize(44, 24));
}

void TrapShackToggle::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    if(!isEnabled())
    {
        painter.setOpacity(0.4);
    }

    QRectF  track(0.5, 0.5, width() - 1.0, height() - 1.0);
    QColor  track_color;

    if(isChecked())
    {
        track_color = hovered ? TrapShackTheme::Get()->AccentHover() : TrapShackTheme::Get()->Accent();
    }
    else
    {
        track_color = hovered ? QColor(0x3A, 0x3A, 0x44) : QColor(0x2E, 0x2E, 0x36);
    }

    painter.setPen(Qt::NoPen);
    painter.setBrush(track_color);
    painter.drawRoundedRect(track, track.height() / 2.0, track.height() / 2.0);

    qreal   knob_size   = height() - 6.0;
    qreal   knob_x      = isChecked() ? (width() - knob_size - 3.0) : 3.0;

    painter.setBrush(QColor(Qt::white));
    painter.drawEllipse(QRectF(knob_x, 3.0, knob_size, knob_size));
}

void TrapShackToggle::enterEvent(QEnterEvent_t* event)
{
    hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void TrapShackToggle::leaveEvent(QEvent* event)
{
    hovered = false;
    update();
    QAbstractButton::leaveEvent(event);
}

/*---------------------------------------------------------*\
| TrapShackNavButton                                        |
\*---------------------------------------------------------*/
TrapShackNavButton::TrapShackNavButton(int glyph_value, const QString& label, QWidget* parent) : QAbstractButton(parent)
{
    glyph = glyph_value;
    setText(label);
    setCheckable(true);
    setAutoExclusive(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QSize TrapShackNavButton::sizeHint() const
{
    return(QSize(200, 48));
}

void TrapShackNavButton::SetBadge(const QString& new_badge)
{
    badge = new_badge;
    update();
}

void TrapShackNavButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    TrapShackTheme* theme = TrapShackTheme::Get();
    QRectF          body(10.0, 2.0, width() - 20.0, height() - 4.0);

    /*-----------------------------------------------------*\
    | Background                                            |
    \*-----------------------------------------------------*/
    if(isChecked())
    {
        /*-------------------------------------------------*\
        | A pill lit from the left in the accent: no edge   |
        | bar, just light fading across                     |
        \*-------------------------------------------------*/
        QColor          a = theme->Accent();
        QColor          strong = a; strong.setAlpha(58);
        QColor          soft   = a; soft.setAlpha(10);
        QColor          edge   = a; edge.setAlpha(70);
        QLinearGradient fill(body.topLeft(), body.topRight());
        fill.setColorAt(0.0, strong);
        fill.setColorAt(1.0, soft);

        painter.setPen(QPen(edge, 1.0));
        painter.setBrush(fill);
        painter.drawRoundedRect(body.adjusted(0.5, 0.5, -0.5, -0.5), 11.0, 11.0);
    }
    else if(hovered)
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 12));
        painter.drawRoundedRect(body, 11.0, 11.0);
    }

    /*-----------------------------------------------------*\
    | Icon                                                  |
    \*-----------------------------------------------------*/
    QRectF icon_rect(body.left() + 12.0, body.top(), 26.0, body.height());

    painter.setFont(IconFont(21));
    painter.setPen(isChecked() ? theme->Accent() : (hovered ? TrapShackTheme::TextPrimary() : TrapShackTheme::TextSecondary()));
    painter.drawText(icon_rect, Qt::AlignCenter, TrapShackRGBFont::icon(glyph));

    /*-----------------------------------------------------*\
    | Label                                                 |
    \*-----------------------------------------------------*/
    QRectF text_rect(icon_rect.right() + 12.0, body.top(), body.width() - 60.0, body.height());

    painter.setFont(TrapShackTheme::UiFont(10.5, isChecked() ? 600 : 500));
    painter.setPen((isChecked() || hovered) ? TrapShackTheme::TextPrimary() : TrapShackTheme::TextSecondary());
    painter.drawText(text_rect, Qt::AlignVCenter | Qt::AlignLeft, text());

    /*-----------------------------------------------------*\
    | Badge (device count)                                  |
    \*-----------------------------------------------------*/
    if(!badge.isEmpty())
    {
        QFont           badge_font  = TrapShackTheme::UiFont(8.0, 600);
        QFontMetrics    metrics(badge_font);
        qreal           badge_w     = qMax(22, metrics.horizontalAdvance(badge) + 12);
        QRectF          badge_rect(body.right() - badge_w - 10.0, body.center().y() - 10.0, badge_w, 20.0);

        painter.setPen(Qt::NoPen);
        painter.setBrush(isChecked() ? QColor(0x2A, 0x2A, 0x32) : TrapShackTheme::SurfaceRaised());
        painter.drawRoundedRect(badge_rect, 10.0, 10.0);

        painter.setFont(badge_font);
        painter.setPen(TrapShackTheme::TextSecondary());
        painter.drawText(badge_rect, Qt::AlignCenter, badge);
    }
}

void TrapShackNavButton::enterEvent(QEnterEvent_t* event)
{
    hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void TrapShackNavButton::leaveEvent(QEvent* event)
{
    hovered = false;
    update();
    QAbstractButton::leaveEvent(event);
}

/*---------------------------------------------------------*\
| TrapShackEffectTile                                       |
\*---------------------------------------------------------*/
TrapShackEffectTile::TrapShackEffectTile(int effect, const QString& label, QWidget* parent) : QAbstractButton(parent)
{
    effect_id       = effect;
    preview_color   = TrapShackTheme::DefaultAccent();

    setText(label);
    setCheckable(true);
    setAutoExclusive(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    frame_timer = new QTimer(this);
    frame_timer->setInterval(33);
    connect(frame_timer, &QTimer::timeout, this, [this]()
    {
        if(!window()->isMinimized())
        {
            update();
        }
    });

    connect(this, &QAbstractButton::toggled, this, [this](bool) { UpdateAnimation(); update(); });
}

int TrapShackEffectTile::EffectId() const
{
    return(effect_id);
}

void TrapShackEffectTile::SetPreviewColor(const QColor& color)
{
    if(color == preview_color)
    {
        return;
    }

    preview_color = color;
    update();
}

void TrapShackEffectTile::SetSupportNote(const QString& note)
{
    support_note = note;
    update();
}

QSize TrapShackEffectTile::sizeHint() const
{
    return(QSize(150, 116));
}

QSize TrapShackEffectTile::minimumSizeHint() const
{
    return(QSize(116, 116));
}

void TrapShackEffectTile::UpdateAnimation()
{
    bool animate = isVisible() && (isChecked() || hovered) && TrapShackGlowPreview::IsAnimated(effect_id);

    if(animate && !frame_timer->isActive())
    {
        frame_timer->start();
    }
    else if(!animate && frame_timer->isActive())
    {
        frame_timer->stop();
        update();
    }
}

void TrapShackEffectTile::showEvent(QShowEvent* event)
{
    QAbstractButton::showEvent(event);
    UpdateAnimation();
}

void TrapShackEffectTile::hideEvent(QHideEvent* event)
{
    QAbstractButton::hideEvent(event);
    frame_timer->stop();
}

void TrapShackEffectTile::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    TrapShackTheme* theme   = TrapShackTheme::Get();
    QRectF          body    = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);

    /*-----------------------------------------------------*\
    | Card                                                  |
    \*-----------------------------------------------------*/
    QColor fill   = hovered ? QColor(0x1F, 0x1F, 0x25) : QColor(0x17, 0x17, 0x1C);
    QColor border = hovered ? QColor(0x34, 0x34, 0x3D) : QColor(0x26, 0x26, 0x2D);

    painter.setPen(QPen(border, 1.0));
    painter.setBrush(fill);
    painter.drawRoundedRect(body, 14.0, 14.0);

    if(isChecked())
    {
        painter.setPen(QPen(theme->Accent(), 1.6));
        painter.setBrush(theme->AccentSoft(22));
        painter.drawRoundedRect(body.adjusted(0.3, 0.3, -0.3, -0.3), 14.0, 14.0);
    }

    /*-----------------------------------------------------*\
    | Preview                                               |
    \*-----------------------------------------------------*/
    QRectF preview(body.left() + 8.0, body.top() + 8.0, body.width() - 16.0, body.height() - 52.0);
    bool   moving = frame_timer->isActive();
    double t      = moving ? TrapShackGlowPreview::Now() : TrapShackGlowPreview::PosterTime(effect_id);

    TrapShackGlowPreview::Paint(painter, preview, 10.0, effect_id, preview_color, 100, 50, t);

    /*-----------------------------------------------------*\
    | Selected tick                                         |
    \*-----------------------------------------------------*/
    if(isChecked())
    {
        QRectF tick(preview.right() - 24.0, preview.top() + 6.0, 18.0, 18.0);

        painter.setPen(Qt::NoPen);
        painter.setBrush(theme->Accent());
        painter.drawEllipse(tick);

        QPen pen(theme->AccentText(), 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.drawLine(QPointF(tick.left() + 5.0, tick.center().y() + 0.5), QPointF(tick.left() + 8.0, tick.bottom() - 5.0));
        painter.drawLine(QPointF(tick.left() + 8.0, tick.bottom() - 5.0), QPointF(tick.right() - 4.5, tick.top() + 5.5));
    }

    /*-----------------------------------------------------*\
    | Label + support note                                  |
    \*-----------------------------------------------------*/
    bool   has_note   = !support_note.isEmpty();
    QRectF label_rect(body.left() + 12.0, preview.bottom() + (has_note ? 5.0 : 10.0), body.width() - 22.0, 20.0);
    QFont  label_font = TrapShackTheme::UiFont(9.75, 600);

    painter.setFont(label_font);
    painter.setPen(TrapShackTheme::TextPrimary());
    painter.drawText(label_rect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(label_font).elidedText(text(), Qt::ElideRight, (int)label_rect.width()));

    if(has_note)
    {
        QRectF note_rect(body.left() + 12.0, label_rect.bottom(), body.width() - 22.0, 15.0);

        painter.setFont(TrapShackTheme::UiFont(8.0));
        painter.setPen(TrapShackTheme::TextMuted());
        painter.drawText(note_rect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(painter.font()).elidedText(support_note, Qt::ElideRight, (int)note_rect.width()));
    }
}

void TrapShackEffectTile::enterEvent(QEnterEvent_t* event)
{
    hovered = true;
    UpdateAnimation();
    update();
    QAbstractButton::enterEvent(event);
}

void TrapShackEffectTile::leaveEvent(QEvent* event)
{
    hovered = false;
    UpdateAnimation();
    update();
    QAbstractButton::leaveEvent(event);
}

/*---------------------------------------------------------*\
| TrapShackSwatch                                           |
\*---------------------------------------------------------*/
TrapShackSwatch::TrapShackSwatch(const QColor& swatch_color, const QString& name, int size, QWidget* parent) : QAbstractButton(parent)
{
    color    = swatch_color;
    diameter = size;

    setToolTip(name);
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QColor TrapShackSwatch::SwatchColor() const
{
    return(color);
}

void TrapShackSwatch::SetSwatchColor(const QColor& new_color)
{
    color = new_color;
    update();
}

QSize TrapShackSwatch::sizeHint() const
{
    return(QSize(diameter + 8, diameter + 8));
}

void TrapShackSwatch::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    QRectF outer(1.5, 1.5, width() - 3.0, height() - 3.0);
    QRectF inner = outer.adjusted(4.0, 4.0, -4.0, -4.0);

    if(isChecked())
    {
        painter.setPen(QPen(TrapShackTheme::TextPrimary(), 2.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(outer);
    }
    else if(hovered)
    {
        painter.setPen(QPen(TrapShackTheme::TextMuted(), 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(outer);
    }

    painter.setPen(QPen(QColor(255, 255, 255, 28), 1.0));
    painter.setBrush(color);
    painter.drawEllipse(inner);
}

void TrapShackSwatch::enterEvent(QEnterEvent_t* event)
{
    hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void TrapShackSwatch::leaveEvent(QEvent* event)
{
    hovered = false;
    update();
    QAbstractButton::leaveEvent(event);
}

/*---------------------------------------------------------*\
| TrapShackDeviceCard                                       |
\*---------------------------------------------------------*/
TrapShackDeviceCard::TrapShackDeviceCard(int glyph_value, const QString& title_text, const QString& subtitle_text, const QString& detail_text, QWidget* parent) : QAbstractButton(parent)
{
    glyph       = glyph_value;
    title       = title_text;
    subtitle    = subtitle_text;
    detail      = detail_text;

    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setToolTip(title_text);
}

void TrapShackDeviceCard::SetTexts(const QString& title_text, const QString& subtitle_text, const QString& detail_text)
{
    title       = title_text;
    subtitle    = subtitle_text;
    detail      = detail_text;
    setToolTip(title_text);
    update();
}

void TrapShackDeviceCard::SetGlyph(int glyph_value)
{
    glyph = glyph_value;
    update();
}

void TrapShackDeviceCard::SetSwatch(const QColor& color)
{
    swatch = color;
    update();
}

QSize TrapShackDeviceCard::sizeHint() const
{
    return(QSize(300, 108));
}

QSize TrapShackDeviceCard::minimumSizeHint() const
{
    return(QSize(240, 108));
}

void TrapShackDeviceCard::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    TrapShackTheme* theme = TrapShackTheme::Get();
    QRectF          body(1.0, 1.0, width() - 2.0, height() - 2.0);
    const qreal     radius = 16.0;

    /*-----------------------------------------------------*\
    | The device's own colour drives the glow; the accent   |
    | stands in when its colour isn't known                 |
    \*-----------------------------------------------------*/
    bool    lit  = swatch.isValid() && ((swatch.red() + swatch.green() + swatch.blue()) > 24);
    QColor  tint = lit ? swatch : theme->Accent();

    QPainterPath shape;
    shape.addRoundedRect(body, radius, radius);

    QLinearGradient fill(body.topLeft(), body.bottomLeft());
    fill.setColorAt(0.0, hovered ? QColor(0x22, 0x22, 0x2A, 215) : QColor(0x18, 0x18, 0x1F, 200));
    fill.setColorAt(1.0, hovered ? QColor(0x18, 0x18, 0x1E, 215) : QColor(0x0F, 0x0F, 0x14, 200));
    painter.fillPath(shape, fill);

    /*-----------------------------------------------------*\
    | Light strip along the bottom edge                     |
    \*-----------------------------------------------------*/
    if(lit)
    {
        painter.save();
        painter.setClipPath(shape);

        QRadialGradient glow(QPointF(body.center().x(), body.bottom() + 6.0), body.width() * 0.55);
        QColor g0 = tint; g0.setAlpha(hovered ? 95 : 70);
        QColor g1 = tint; g1.setAlpha(0);
        glow.setColorAt(0.0, g0);
        glow.setColorAt(1.0, g1);
        painter.fillRect(body, glow);

        QLinearGradient line(body.left(), 0.0, body.right(), 0.0);
        QColor l0 = tint; l0.setAlpha(0);
        QColor l1 = tint; l1.setAlpha(230);
        line.setColorAt(0.0, l0);
        line.setColorAt(0.5, l1);
        line.setColorAt(1.0, l0);
        painter.fillRect(QRectF(body.left() + 18.0, body.bottom() - 2.5, body.width() - 36.0, 2.0), line);

        painter.restore();
    }

    painter.setPen(QPen(hovered ? QColor(tint.red(), tint.green(), tint.blue(), 150) : TrapShackTheme::Border(), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(shape);

    /*-----------------------------------------------------*\
    | Icon tile                                             |
    \*-----------------------------------------------------*/
    QRectF icon_box(body.left() + 18.0, body.top() + 18.0, 48.0, 48.0);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(tint.red(), tint.green(), tint.blue(), 34));
    painter.drawRoundedRect(icon_box, 13.0, 13.0);

    painter.setFont(IconFont(23));
    painter.setPen(lit ? tint.lighter(115) : theme->Accent());
    painter.drawText(icon_box, Qt::AlignCenter, TrapShackRGBFont::icon(glyph));

    /*-----------------------------------------------------*\
    | Texts                                                 |
    \*-----------------------------------------------------*/
    qreal   text_left   = icon_box.right() + 16.0;
    qreal   text_width  = body.right() - text_left - 42.0;

    QFont   title_font  = TrapShackTheme::UiFont(10.75, 600);
    QFont   sub_font    = TrapShackTheme::UiFont(9.0);
    QFont   detail_font = TrapShackTheme::UiFont(8.5);

    painter.setFont(title_font);
    painter.setPen(TrapShackTheme::TextPrimary());
    painter.drawText(QRectF(text_left, body.top() + 16.0, text_width, 24.0), Qt::AlignLeft | Qt::AlignVCenter,
                     QFontMetrics(title_font).elidedText(title, Qt::ElideRight, (int)text_width));

    painter.setFont(sub_font);
    painter.setPen(TrapShackTheme::TextSecondary());
    painter.drawText(QRectF(text_left, body.top() + 40.0, text_width, 18.0), Qt::AlignLeft | Qt::AlignVCenter,
                     QFontMetrics(sub_font).elidedText(subtitle, Qt::ElideRight, (int)text_width));

    painter.setFont(detail_font);
    painter.setPen(TrapShackTheme::TextMuted());
    painter.drawText(QRectF(text_left, body.top() + 60.0, text_width, 18.0), Qt::AlignLeft | Qt::AlignVCenter,
                     QFontMetrics(detail_font).elidedText(detail, Qt::ElideRight, (int)text_width));

    /*-----------------------------------------------------*\
    | Chevron (the icon tint and light strip already show   |
    | the device's colour)                                  |
    \*-----------------------------------------------------*/
    QPen chevron(hovered ? TrapShackTheme::TextPrimary() : TrapShackTheme::TextMuted(), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(chevron);

    QPointF tip(body.right() - 20.0, body.center().y());
    painter.drawLine(QPointF(tip.x() - 4.0, tip.y() - 5.0), tip);
    painter.drawLine(tip, QPointF(tip.x() - 4.0, tip.y() + 5.0));
}

void TrapShackDeviceCard::enterEvent(QEnterEvent_t* event)
{
    hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void TrapShackDeviceCard::leaveEvent(QEvent* event)
{
    hovered = false;
    update();
    QAbstractButton::leaveEvent(event);
}

/*---------------------------------------------------------*\
| TrapShackFlowLayout                                       |
\*---------------------------------------------------------*/
TrapShackFlowLayout::TrapShackFlowLayout(QWidget* parent, int horizontal_spacing, int vertical_spacing) : QLayout(parent)
{
    h_space = horizontal_spacing;
    v_space = vertical_spacing;
    setContentsMargins(0, 0, 0, 0);
}

TrapShackFlowLayout::~TrapShackFlowLayout()
{
    QLayoutItem* item;

    while((item = takeAt(0)) != nullptr)
    {
        delete item;
    }
}

void TrapShackFlowLayout::addItem(QLayoutItem* item)
{
    items.append(item);
}

int TrapShackFlowLayout::count() const
{
    return((int)items.size());
}

QLayoutItem* TrapShackFlowLayout::itemAt(int index) const
{
    return((index >= 0 && index < (int)items.size()) ? items.at(index) : nullptr);
}

QLayoutItem* TrapShackFlowLayout::takeAt(int index)
{
    return((index >= 0 && index < (int)items.size()) ? items.takeAt(index) : nullptr);
}

Qt::Orientations TrapShackFlowLayout::expandingDirections() const
{
    return(Qt::Orientations());
}

bool TrapShackFlowLayout::hasHeightForWidth() const
{
    return(true);
}

int TrapShackFlowLayout::heightForWidth(int width) const
{
    return(DoLayout(QRect(0, 0, width, 0), true));
}

QSize TrapShackFlowLayout::minimumSize() const
{
    QSize size;

    for(QLayoutItem* item : items)
    {
        size = size.expandedTo(item->minimumSize());
    }

    QMargins margins = contentsMargins();
    size += QSize(margins.left() + margins.right(), margins.top() + margins.bottom());

    return(size);
}

QSize TrapShackFlowLayout::sizeHint() const
{
    return(minimumSize());
}

void TrapShackFlowLayout::setGeometry(const QRect& rect)
{
    QLayout::setGeometry(rect);
    DoLayout(rect, false);
}

int TrapShackFlowLayout::DoLayout(const QRect& rect, bool test_only) const
{
    QMargins    margins     = contentsMargins();
    QRect       area        = rect.adjusted(margins.left(), margins.top(), -margins.right(), -margins.bottom());
    int         x           = area.x();
    int         y           = area.y();
    int         line_height = 0;

    for(QLayoutItem* item : items)
    {
        if(item->widget() != nullptr && !item->widget()->isVisibleTo(item->widget()->parentWidget()))
        {
            continue;
        }

        QSize   hint    = item->sizeHint();
        int     next_x  = x + hint.width() + h_space;

        if(((next_x - h_space) > area.right() + 1) && (line_height > 0))
        {
            x           = area.x();
            y           = y + line_height + v_space;
            next_x      = x + hint.width() + h_space;
            line_height = 0;
        }

        if(!test_only)
        {
            item->setGeometry(QRect(QPoint(x, y), hint));
        }

        x           = next_x;
        line_height = qMax(line_height, hint.height());
    }

    return(y + line_height - rect.y() + margins.bottom());
}


/*---------------------------------------------------------*\
| TrapShackAmbient                                          |
\*---------------------------------------------------------*/
TrapShackAmbient::TrapShackAmbient(QWidget* parent) : QWidget(parent)
{
    current = from = to = TrapShackTheme::Get()->Accent();

    fade = new QVariantAnimation(this);
    fade->setDuration(650);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::InOutCubic);

    connect(fade, &QVariantAnimation::valueChanged, this, [this](const QVariant& value)
    {
        double t = value.toDouble();
        current = QColor::fromRgbF(from.redF()   + (to.redF()   - from.redF())   * t,
                                   from.greenF() + (to.greenF() - from.greenF()) * t,
                                   from.blueF()  + (to.blueF()  - from.blueF())  * t,
                                   from.alphaF() + (to.alphaF() - from.alphaF()) * t);
        update();
    });
}

void TrapShackAmbient::SetGlow(const QColor& color)
{
    if(color == to)
    {
        return;
    }

    from = current;
    to   = color;
    fade->stop();
    fade->start();
}

void TrapShackAmbient::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    QRectF   area   = rect();
    qreal    span   = qMax(area.width(), area.height());

    painter.fillRect(area, QColor(0x07, 0x07, 0x0A));

    auto glow = [&](QPointF centre, qreal radius, int alpha)
    {
        QColor inner = current; inner.setAlpha(qBound(0, (int)(alpha * current.alphaF()), 255));
        QColor mid   = current; mid.setAlpha(qBound(0, (int)(alpha * 0.35 * current.alphaF()), 255));
        QColor outer = current; outer.setAlpha(0);

        QRadialGradient gradient(centre, radius);
        gradient.setColorAt(0.0, inner);
        gradient.setColorAt(0.45, mid);
        gradient.setColorAt(1.0, outer);
        painter.fillRect(area, gradient);
    };

    /* One big wash from the top right, a smaller one low on the left */
    glow(QPointF(area.width() * 0.88, -area.height() * 0.12), span * 0.80, 86);
    glow(QPointF(area.width() * 0.10,  area.height() * 1.08), span * 0.58, 46);
}
