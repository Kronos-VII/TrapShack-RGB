/*---------------------------------------------------------*\
| TrapShackWidgets.cpp                                      |
|                                                           |
|   Small custom-painted controls used across the           |
|   TrapShack RGB interface                                 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackWidgets.h"
#include "TrapShackTheme.h"
#include "TrapShackLighting.h"
#include "TrapShackRGBFont.h"

#include <QConicalGradient>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QFontMetrics>
#include <QLinearGradient>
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

QFrame* MakeDivider(QWidget* parent)
{
    QFrame* divider = new QFrame(parent);
    divider->setObjectName("Divider");
    divider->setFrameShape(QFrame::NoFrame);
    divider->setFixedHeight(1);
    return(divider);
}

void SetVariant(QWidget* widget, const char* variant)
{
    widget->setProperty("variant", QString(variant));
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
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
        QColor          a   = theme->Accent();
        QLinearGradient fill(body.left(), 0.0, body.right(), 0.0);
        fill.setColorAt(0.0, QColor(a.red(), a.green(), a.blue(), 58));
        fill.setColorAt(1.0, QColor(a.red(), a.green(), a.blue(), 8));

        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawRoundedRect(body, 11.0, 11.0);

        /*-------------------------------------------------*\
        | Indicator bar with a soft glow                    |
        \*-------------------------------------------------*/
        QRadialGradient glow(QPointF(0.0, height() / 2.0), 22.0);
        glow.setColorAt(0.0, QColor(a.red(), a.green(), a.blue(), 90));
        glow.setColorAt(1.0, QColor(a.red(), a.green(), a.blue(), 0));
        painter.setBrush(glow);
        painter.drawEllipse(QPointF(0.0, height() / 2.0), 22.0, 22.0);

        painter.setBrush(a);
        painter.drawRoundedRect(QRectF(0.0, 13.0, 4.0, height() - 26.0), 2.0, 2.0);
    }
    else if(hovered)
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(TrapShackTheme::SurfaceRaised());
        painter.drawRoundedRect(body, 10.0, 10.0);
    }

    /*-----------------------------------------------------*\
    | Icon                                                  |
    \*-----------------------------------------------------*/
    QRectF icon_rect(body.left() + 12.0, body.top(), 22.0, body.height());

    painter.setFont(IconFont(18));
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
        painter.setBrush(isChecked() ? theme->Accent() : TrapShackTheme::SurfaceHover());
        painter.drawRoundedRect(badge_rect, 10.0, 10.0);

        painter.setFont(badge_font);
        painter.setPen(isChecked() ? theme->AccentText() : TrapShackTheme::TextSecondary());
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
}

int TrapShackEffectTile::EffectId() const
{
    return(effect_id);
}

void TrapShackEffectTile::SetPreviewColor(const QColor& color)
{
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
    return(QSize(150, 112));
}

QSize TrapShackEffectTile::minimumSizeHint() const
{
    return(QSize(112, 112));
}

void TrapShackEffectTile::PaintPreview(QPainter& painter, const QRectF& area)
{
    QPainterPath clip;
    clip.addRoundedRect(area, 9.0, 9.0);

    painter.save();
    painter.setClipPath(clip);
    painter.setPen(Qt::NoPen);

    QColor  dark(0x0C, 0x0C, 0x0F);
    QColor  c = preview_color;

    switch(effect_id)
    {
        case EFFECT_STATIC:
            {
                QLinearGradient gradient(area.topLeft(), area.bottomLeft());
                gradient.setColorAt(0.0, c.lighter(125));
                gradient.setColorAt(1.0, c.darker(115));
                painter.fillRect(area, gradient);
            }
            break;

        case EFFECT_BREATHING:
            {
                painter.fillRect(area, dark);

                QRadialGradient gradient(area.center(), area.width() * 0.45);
                QColor          mid = c;
                QColor          edge = c;
                mid.setAlpha(140);
                edge.setAlpha(0);
                gradient.setColorAt(0.0, c);
                gradient.setColorAt(0.45, mid);
                gradient.setColorAt(1.0, edge);
                painter.fillRect(area, gradient);
            }
            break;

        case EFFECT_FLASH:
            {
                painter.fillRect(area, dark);

                int     bars    = 6;
                qreal   bar_w   = area.width() / bars;

                for(int bar = 0; bar < bars; bar += 2)
                {
                    painter.fillRect(QRectF(area.left() + bar * bar_w, area.top(), bar_w, area.height()), c);
                }
            }
            break;

        case EFFECT_SPECTRUM:
            {
                QConicalGradient gradient(area.center(), 90.0);
                gradient.setColorAt(0.00, QColor(255,   0,   0));
                gradient.setColorAt(0.17, QColor(255,   0, 255));
                gradient.setColorAt(0.33, QColor(  0,   0, 255));
                gradient.setColorAt(0.50, QColor(  0, 255, 255));
                gradient.setColorAt(0.67, QColor(  0, 255,   0));
                gradient.setColorAt(0.83, QColor(255, 255,   0));
                gradient.setColorAt(1.00, QColor(255,   0,   0));
                painter.fillRect(area, gradient);

                QColor veil(0, 0, 0, 60);
                painter.fillRect(area, veil);
            }
            break;

        case EFFECT_RAINBOW:
            {
                QLinearGradient gradient(area.topLeft(), area.bottomRight());
                gradient.setColorAt(0.00, QColor(255,  20,  20));
                gradient.setColorAt(0.20, QColor(255, 160,   0));
                gradient.setColorAt(0.40, QColor(230, 255,  30));
                gradient.setColorAt(0.60, QColor( 30, 230,  90));
                gradient.setColorAt(0.80, QColor( 30, 120, 255));
                gradient.setColorAt(1.00, QColor(190,  40, 255));
                painter.fillRect(area, gradient);
            }
            break;

        case EFFECT_COMET:
            {
                painter.fillRect(area, dark);

                qreal           y       = area.center().y();
                QColor          tail    = c;
                tail.setAlpha(0);
                QLinearGradient gradient(QPointF(area.left() + area.width() * 0.10, y), QPointF(area.left() + area.width() * 0.72, y));
                gradient.setColorAt(0.0, tail);
                gradient.setColorAt(1.0, c);

                painter.setBrush(gradient);
                painter.drawRoundedRect(QRectF(area.left() + area.width() * 0.10, y - 4.0, area.width() * 0.62, 8.0), 4.0, 4.0);

                QRadialGradient glow(QPointF(area.left() + area.width() * 0.72, y), 18.0);
                QColor          glow_edge = c;
                glow_edge.setAlpha(0);
                glow.setColorAt(0.0, QColor(255, 255, 255));
                glow.setColorAt(0.25, c);
                glow.setColorAt(1.0, glow_edge);
                painter.setBrush(glow);
                painter.drawEllipse(QPointF(area.left() + area.width() * 0.72, y), 18.0, 18.0);
            }
            break;

        case EFFECT_STARLIGHT:
            {
                painter.fillRect(area, dark);

                static const qreal stars[][3] =
                {
                    { 0.12, 0.25, 1.0 }, { 0.30, 0.65, 0.6 }, { 0.45, 0.20, 0.8 }, { 0.58, 0.55, 1.0 },
                    { 0.72, 0.30, 0.5 }, { 0.86, 0.70, 0.9 }, { 0.20, 0.82, 0.7 }, { 0.92, 0.18, 0.6 },
                    { 0.38, 0.40, 0.4 }, { 0.66, 0.82, 0.7 }, { 0.08, 0.55, 0.5 }, { 0.80, 0.48, 0.3 },
                };

                for(const auto& star : stars)
                {
                    QPointF center(area.left() + area.width() * star[0], area.top() + area.height() * star[1]);
                    qreal   radius = 2.0 + 3.0 * star[2];
                    QColor  core   = c;
                    QColor  edge   = c;
                    core.setAlphaF(star[2]);
                    edge.setAlpha(0);

                    QRadialGradient glow(center, radius * 2.2);
                    glow.setColorAt(0.0, core);
                    glow.setColorAt(1.0, edge);
                    painter.setBrush(glow);
                    painter.drawEllipse(center, radius * 2.2, radius * 2.2);
                }
            }
            break;

        case EFFECT_OFF:
        default:
            {
                painter.fillRect(area, dark);

                QPointF center  = area.center();
                qreal   radius  = qMin(area.width(), area.height()) * 0.20;
                QPen    pen(TrapShackTheme::TextMuted(), 2.4, Qt::SolidLine, Qt::RoundCap);

                painter.setPen(pen);
                painter.setBrush(Qt::NoBrush);
                painter.drawArc(QRectF(center.x() - radius, center.y() - radius, radius * 2.0, radius * 2.0), 125 * 16, 290 * 16);
                painter.drawLine(QPointF(center.x(), center.y() - radius - 2.0), QPointF(center.x(), center.y() - 2.0));
            }
            break;
    }

    painter.restore();
}

void TrapShackEffectTile::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    TrapShackTheme* theme   = TrapShackTheme::Get();
    QRectF          body(1.0, 1.0, width() - 2.0, height() - 2.0);

    /*-----------------------------------------------------*\
    | Card                                                  |
    \*-----------------------------------------------------*/
    QColor fill   = hovered ? TrapShackTheme::SurfaceHover() : TrapShackTheme::SurfaceRaised();
    QColor border = TrapShackTheme::Border();

    if(isChecked())
    {
        fill   = TrapShackTheme::SurfaceRaised();
        border = theme->Accent();
    }

    painter.setPen(QPen(border, isChecked() ? 2.0 : 1.0));
    painter.setBrush(fill);
    painter.drawRoundedRect(body, 14.0, 14.0);

    if(isChecked())
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(theme->AccentSoft(26));
        painter.drawRoundedRect(body, 14.0, 14.0);
    }

    /*-----------------------------------------------------*\
    | Preview                                               |
    \*-----------------------------------------------------*/
    QRectF preview(body.left() + 9.0, body.top() + 9.0, body.width() - 18.0, body.height() * 0.52);
    PaintPreview(painter, preview);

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
    QRectF label_rect(body.left() + 11.0, preview.bottom() + 6.0, body.width() - 20.0, 20.0);
    QFont  label_font = TrapShackTheme::UiFont(9.75, 600);

    painter.setFont(label_font);
    painter.setPen(TrapShackTheme::TextPrimary());
    painter.drawText(label_rect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(label_font).elidedText(text(), Qt::ElideRight, (int)label_rect.width()));

    if(!support_note.isEmpty())
    {
        QRectF note_rect(body.left() + 11.0, label_rect.bottom(), body.width() - 20.0, 16.0);

        painter.setFont(TrapShackTheme::UiFont(8.0));
        painter.setPen(TrapShackTheme::TextMuted());
        painter.drawText(note_rect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(painter.font()).elidedText(support_note, Qt::ElideRight, (int)note_rect.width()));
    }
}

void TrapShackEffectTile::enterEvent(QEnterEvent_t* event)
{
    hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void TrapShackEffectTile::leaveEvent(QEvent* event)
{
    hovered = false;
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
    fill.setColorAt(0.0, hovered ? QColor(0x1F, 0x1F, 0x26) : QColor(0x18, 0x18, 0x1D));
    fill.setColorAt(1.0, hovered ? QColor(0x17, 0x17, 0x1C) : QColor(0x11, 0x11, 0x14));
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
    | Current colour + chevron                              |
    \*-----------------------------------------------------*/
    if(swatch.isValid())
    {
        QPointF dot(body.right() - 24.0, body.top() + 26.0);
        if(lit)
        {
            QRadialGradient halo(dot, 12.0);
            QColor h0 = swatch; h0.setAlpha(120);
            QColor h1 = swatch; h1.setAlpha(0);
            halo.setColorAt(0.0, h0);
            halo.setColorAt(1.0, h1);
            painter.setPen(Qt::NoPen);
            painter.setBrush(halo);
            painter.drawEllipse(dot, 12.0, 12.0);
        }
        painter.setPen(QPen(QColor(255, 255, 255, 50), 1.0));
        painter.setBrush(lit ? swatch : QColor(0x22, 0x22, 0x28));
        painter.drawEllipse(dot, 6.0, 6.0);
    }

    QPen chevron(hovered ? TrapShackTheme::TextPrimary() : TrapShackTheme::TextMuted(), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(chevron);

    QPointF tip(body.right() - 20.0, body.center().y() + 8.0);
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
