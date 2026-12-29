/*---------------------------------------------------------*\
| TrapShackWidgets.h                                        |
|                                                           |
|   Small custom-painted controls used across the           |
|   TrapShack RGB interface                                 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QWidget>
#include <QVariantAnimation>

#include <QtGlobal>
#include <QAbstractButton>
#include <QTimer>
#include <QColor>
#include <QFrame>
#include <QLabel>
#include <QLayout>
#include <QList>
#include <QPixmap>
#include <QString>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QEnterEvent>
typedef QEnterEvent QEnterEvent_t;
#else
#include <QEvent>
typedef QEvent QEnterEvent_t;
#endif

class QPainter;
class QHBoxLayout;
class QVBoxLayout;
class QPushButton;

/*---------------------------------------------------------*\
| Layout helpers                                            |
\*---------------------------------------------------------*/
namespace TrapShackUi
{
    /*-----------------------------------------------------*\
    | "TrapShack RGB" wordmark as rich text                 |
    \*-----------------------------------------------------*/
    QString     WordmarkMarkup(int pixel_size);

    QFrame*         MakeCard(QWidget* parent = nullptr);
    QLabel*         MakeLabel(const QString& text, const char* object_name, QWidget* parent = nullptr);
    QLabel*         MakeSectionLabel(const QString& text, QWidget* parent = nullptr);  /* small caption */
    QLabel*         MakeCardHeading(const QString& text, QWidget* parent = nullptr);   /* a card's title */
    QLabel*         MakeIconLabel(int glyph, int pixel_size, QWidget* parent = nullptr);
    QFrame*         MakeDivider(QWidget* parent = nullptr);
    QVBoxLayout*    MakeGroup(QVBoxLayout* into, const QString& title, QWidget* parent);    /* a box of rows under its title; gives the box's layout */
    void            SetVariant(QWidget* widget, const char* variant);

    /* A page of widgets in the app's own frame: Back, the two strokes, its name, a word on it. Gives the Back button */
    QPushButton*    FillPanel(QWidget* panel, const QString& title, const QString& note, QWidget* content);
    QPixmap         LoadLogo(int logical_size, qreal device_pixel_ratio, bool small_variant = false);

    /*-----------------------------------------------------*\
    | Page scaffolding: a scrollable page body and a title  |
    | row.  MakePageHeader returns the title row so pages   |
    | can add widgets on its right-hand side.               |
    \*-----------------------------------------------------*/
    QVBoxLayout*    MakeScrollPage(QWidget* page);
    QHBoxLayout*    MakePageHeader(QVBoxLayout* body, const QString& title, const QString& subtitle);
}

/*---------------------------------------------------------*\
| Toggle switch                                             |
\*---------------------------------------------------------*/
class TrapShackToggle : public QAbstractButton
{
    Q_OBJECT

public:
    explicit TrapShackToggle(QWidget* parent = nullptr);

    QSize           sizeHint() const override;

protected:
    void            paintEvent(QPaintEvent* event) override;
    void            enterEvent(QEnterEvent_t* event) override;
    void            leaveEvent(QEvent* event) override;

private:
    bool            hovered = false;
};

/*---------------------------------------------------------*\
| Sidebar navigation item                                   |
\*---------------------------------------------------------*/
class TrapShackNavButton : public QAbstractButton
{
    Q_OBJECT

public:
    TrapShackNavButton(int glyph, const QString& label, QWidget* parent = nullptr);

    QSize           sizeHint() const override;
    void            SetBadge(const QString& badge);

protected:
    void            paintEvent(QPaintEvent* event) override;
    void            enterEvent(QEnterEvent_t* event) override;
    void            leaveEvent(QEvent* event) override;

private:
    int             glyph;
    QString         badge;
    bool            hovered = false;
};

/*---------------------------------------------------------*\
| Effect tile with a painted preview                        |
\*---------------------------------------------------------*/
class TrapShackEffectTile : public QAbstractButton
{
    Q_OBJECT

public:
    TrapShackEffectTile(int effect_id, const QString& label, QWidget* parent = nullptr);

    int             EffectId() const;
    void            SetPreviewColor(const QColor& color);
    void            SetSupportNote(const QString& note);

    QSize           sizeHint() const override;
    QSize           minimumSizeHint() const override;

protected:
    void            paintEvent(QPaintEvent* event) override;
    void            enterEvent(QEnterEvent_t* event) override;
    void            leaveEvent(QEvent* event) override;
    void            showEvent(QShowEvent* event) override;
    void            hideEvent(QHideEvent* event) override;

private:
    /*-----------------------------------------------------*\
    | Only the selected and the hovered tile animate        |
    \*-----------------------------------------------------*/
    void            UpdateAnimation();

    int             effect_id;
    QColor          preview_color;
    QString         support_note;
    bool            hovered = false;
    QTimer*         frame_timer = nullptr;
};

/*---------------------------------------------------------*\
| Round colour swatch                                       |
\*---------------------------------------------------------*/
class TrapShackSwatch : public QAbstractButton
{
    Q_OBJECT

public:
    TrapShackSwatch(const QColor& color, const QString& name, int diameter = 30, QWidget* parent = nullptr);

    QColor          SwatchColor() const;
    void            SetSwatchColor(const QColor& color);
    QSize           sizeHint() const override;

protected:
    void            paintEvent(QPaintEvent* event) override;
    void            enterEvent(QEnterEvent_t* event) override;
    void            leaveEvent(QEvent* event) override;

private:
    QColor          color;
    int             diameter;
    bool            hovered = false;
};

/*---------------------------------------------------------*\
| Device card for the Devices page                          |
\*---------------------------------------------------------*/
class TrapShackDeviceCard : public QAbstractButton
{
    Q_OBJECT

public:
    TrapShackDeviceCard(int glyph, const QString& title, const QString& subtitle, const QString& detail, QWidget* parent = nullptr);

    void            SetTexts(const QString& title, const QString& subtitle, const QString& detail);
    void            SetGlyph(int glyph);
    void            SetSwatch(const QColor& color);

    QSize           sizeHint() const override;
    QSize           minimumSizeHint() const override;

protected:
    void            paintEvent(QPaintEvent* event) override;
    void            enterEvent(QEnterEvent_t* event) override;
    void            leaveEvent(QEvent* event) override;

private:
    int             glyph;
    QString         title;
    QString         subtitle;
    QString         detail;
    QColor          swatch;
    bool            hovered = false;
};

/*---------------------------------------------------------*\
| Wrapping row layout (device chips)                        |
\*---------------------------------------------------------*/
class TrapShackFlowLayout : public QLayout
{
public:
    explicit TrapShackFlowLayout(QWidget* parent = nullptr, int horizontal_spacing = 8, int vertical_spacing = 8);
    ~TrapShackFlowLayout();

    void                addItem(QLayoutItem* item) override;
    int                 count() const override;
    QLayoutItem*        itemAt(int index) const override;
    QLayoutItem*        takeAt(int index) override;
    Qt::Orientations    expandingDirections() const override;
    bool                hasHeightForWidth() const override;
    int                 heightForWidth(int width) const override;
    QSize               minimumSize() const override;
    QSize               sizeHint() const override;
    void                setGeometry(const QRect& rect) override;

private:
    int                 DoLayout(const QRect& rect, bool test_only) const;

    QList<QLayoutItem*> items;
    int                 h_space;
    int                 v_space;
};

/*---------------------------------------------------------*\
| The window's backdrop: near-black with large soft glows   |
| in the current lighting colour, eased between colours.    |
| Painted only when the colour changes or the window        |
| resizes, so it costs nothing while idle.                  |
\*---------------------------------------------------------*/
class TrapShackAmbient : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackAmbient(QWidget* parent = nullptr);
    void            SetGlow(const QColor& color);

protected:
    void            paintEvent(QPaintEvent* event) override;

private:
    QColor          from;
    QColor          to;
    QColor          current;
    QVariantAnimation* fade;
};

