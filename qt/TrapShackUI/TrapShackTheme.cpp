/*---------------------------------------------------------*\
| TrapShackTheme.cpp                                        |
|                                                           |
|   Colours, fonts and the application style sheet for the  |
|   TrapShack RGB interface                                 |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackTheme.h"
#include "TrapShackSurface.h"
#include <QHash>
#include <QImage>
#include "ResourceManager.h"

#include <QApplication>
#include <QFontDatabase>
#include <QPalette>
#include <algorithm>
#include <QSettings>
#include <QStyleFactory>

static TrapShackTheme* theme_instance = nullptr;

TrapShackTheme* TrapShackTheme::Get()
{
    if(theme_instance == nullptr)
    {
        theme_instance = new TrapShackTheme();
    }

    return(theme_instance);
}

TrapShackTheme::TrapShackTheme() : QObject(nullptr)
{
    /*-----------------------------------------------------*\
    | Windows' own face there, the bundled Inter elsewhere. |
    | The same one the new interface uses                   |
    \*-----------------------------------------------------*/
    ui_family = "Segoe UI";

#ifndef _WIN32
    if(QCoreApplication::instance() != nullptr && QFontDatabase::addApplicationFont(":/qml/fonts/Inter.ttf") >= 0)
    {
        ui_family = "Inter";
    }
#endif

    display_family = ui_family;

    /*-----------------------------------------------------*\
    | Load the saved accent                                 |
    \*-----------------------------------------------------*/
    QColor saved(Settings()->value("appearance/accent", DefaultAccent().name()).toString());

    /*-----------------------------------------------------*\
    | The reds the app came with before move on to today's  |
    \*-----------------------------------------------------*/
    const bool earlier_red = saved == QColor(0xE5, 0x09, 0x20) || saved == QColor(0xE3, 0x17, 0x1E) || saved == QColor(0xEF, 0x17, 0x30)
                          || saved == QColor(0xE6, 0x00, 0x12);

    accent = saved.isValid() && !earlier_red ? saved : DefaultAccent();
}

/*---------------------------------------------------------*\
| Fixed palette                                             |
\*---------------------------------------------------------*/
QColor TrapShackTheme::Window()         { return(QColor(0x0B, 0x0B, 0x0C)); }
QColor TrapShackTheme::Sidebar()        { return(QColor(0x08, 0x08, 0x09)); }
QColor TrapShackTheme::Surface()        { return(QColor(0x10, 0x10, 0x11)); }
QColor TrapShackTheme::SurfaceRaised()  { return(QColor(0x1A, 0x1A, 0x1B)); }
QColor TrapShackTheme::SurfaceHover()   { return(QColor(0x22, 0x22, 0x24)); }
QColor TrapShackTheme::Border()         { return(QColor(0x2C, 0x2C, 0x2E)); }
QColor TrapShackTheme::TextPrimary()    { return(QColor(0xF5, 0xF5, 0xF5)); }
QColor TrapShackTheme::TextSecondary()  { return(QColor(0xC2, 0xC2, 0xC6)); }
QColor TrapShackTheme::TextMuted()      { return(QColor(0x8E, 0x8E, 0x94)); }
QColor TrapShackTheme::Success()        { return(QColor(0x16, 0xD0, 0x2E)); }
QColor TrapShackTheme::Warning()        { return(QColor(0xE6, 0xAC, 0x42)); }

QImage TrapShackTheme::TintedLogo(const QString& path, const QColor& accent)
{
    /* It comes in the app's own red */
    if(accent == DefaultAccent())
    {
        return(QImage(path));
    }

    static QHash<QString, QImage> cache;
    QString key = path + "|" + accent.name();

    if(cache.contains(key))
    {
        return(cache.value(key));
    }

    QImage image = QImage(path).convertToFormat(QImage::Format_ARGB32);

    float ah = 0, as = 0, av = 0;
    accent.getHsvF(&ah, &as, &av);
    if(ah < 0) ah = 0;     /* grey or white accent: hue doesn't matter */

    for(int y = 0; y < image.height(); y++)
    {
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for(int x = 0; x < image.width(); x++)
        {
            QRgb   px = line[x];
            int    a  = qAlpha(px);
            if(a == 0) continue;

            QColor c = QColor::fromRgb(px);
            float  h = 0, sat = 0, v = 0;
            c.getHsvF(&h, &sat, &v);

            /* Only the coloured parts take the accent */
            if(sat > 0.18f)
            {
                c.setHsvF(ah, qBound(0.0f, sat * as, 1.0f), qBound(0.0f, v * (0.85f + 0.15f * av), 1.0f));
                line[x] = qRgba(c.red(), c.green(), c.blue(), a);
            }
        }
    }

    if(cache.size() > 16) cache.clear();
    cache.insert(key, image);
    return(image);
}

QColor TrapShackTheme::DefaultAccent()
{
    return(QColor(0xE5, 0x09, 0x14));
}

QVector<TrapShackAccentPreset> TrapShackTheme::Presets()
{
    QVector<TrapShackAccentPreset> presets;

    presets.append({ "TrapShack Red",   QColor(0xE5, 0x09, 0x14) });
    presets.append({ "Crimson",         QColor(0xB0, 0x0B, 0x2E) });
    presets.append({ "Ember",           QColor(0xFF, 0x5F, 0x15) });
    presets.append({ "Gold",            QColor(0xF2, 0xB4, 0x0A) });
    presets.append({ "Toxic",           QColor(0x3D, 0xD6, 0x5A) });
    presets.append({ "Cyan",            QColor(0x10, 0xC5, 0xD6) });
    presets.append({ "Ice Blue",        QColor(0x3B, 0x82, 0xF6) });
    presets.append({ "Violet",          QColor(0x8B, 0x5C, 0xF6) });
    presets.append({ "Pink",            QColor(0xEC, 0x48, 0x99) });
    presets.append({ "Silver",          QColor(0xC9, 0xCD, 0xD6) });

    return(presets);
}

/*---------------------------------------------------------*\
| Accent                                                    |
\*---------------------------------------------------------*/
QColor TrapShackTheme::Accent() const
{
    return(dressed.isValid() ? dressed : accent);
}

QColor TrapShackTheme::AccentHover() const
{
    return(accent.lighter(118));
}

QColor TrapShackTheme::AccentSoft(int alpha) const
{
    QColor soft = accent;
    soft.setAlpha(alpha);
    return(soft);
}

QColor TrapShackTheme::AccentText() const
{
    /*-----------------------------------------------------*\
    | Dark text on bright accents (gold, silver, cyan...)   |
    \*-----------------------------------------------------*/
    qreal luminance = 0.2126 * accent.redF() + 0.7152 * accent.greenF() + 0.0722 * accent.blueF();

    return((luminance > 0.55) ? QColor(0x0A, 0x0A, 0x0C) : QColor(0xFF, 0xFF, 0xFF));
}

void TrapShackTheme::SetAccent(const QColor& color)
{
    if(!color.isValid() || (color == accent && !dressed.isValid()))
    {
        return;
    }

    accent  = color;
    dressed = QColor();

    Settings()->setValue("appearance/accent", accent.name());
    Settings()->sync();

    if(!lazy)
    {
        ApplyToApplication();
    }

    emit AccentChanged(accent);
}

bool TrapShackTheme::MatchLighting()
{
    return(Settings()->value("appearance/match_lighting", true).toBool());
}

void TrapShackTheme::SetMatchLighting(bool on)
{
    Settings()->setValue("appearance/match_lighting", on);
    Settings()->sync();
}

QColor TrapShackTheme::Readable(const QColor& color)
{
    float h = 0, s = 0, v = 0;
    color.getHsvF(&h, &s, &v);

    /* A plain red light is TrapShack's own red */
    if(s > 0.9f && v > 0.5f && h >= 0.0f && (h < 0.02f || h > 0.97f))
    {
        return(DefaultAccent());
    }

    QColor out = QColor::fromHsvF((std::max)(0.0f, h), s, (std::max)(v, 0.88f));

    /* Deep blues and violets need a little white mixed in to be seen on black */
    while(s > 0.3f && 0.2126 * out.redF() + 0.7152 * out.greenF() + 0.0722 * out.blueF() < 0.17)
    {
        s  -= 0.02f;
        out = QColor::fromHsvF((std::max)(0.0f, h), s, (std::max)(v, 0.88f));
    }
    return(out);
}

void TrapShackTheme::DressClassicPages(const QColor& shown)
{
    lazy = true;

    if(shown.isValid() && shown != dressed)
    {
        dressed = shown;
        ApplyToApplication();
    }
}

/*---------------------------------------------------------*\
| Fonts                                                     |
\*---------------------------------------------------------*/
QString TrapShackTheme::UiFontFamily()
{
    if(theme_instance != nullptr && !theme_instance->ui_family.isEmpty())
    {
        return(theme_instance->ui_family);
    }

#ifdef _WIN32
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QStringList families = QFontDatabase::families();
#else
    QStringList families = QFontDatabase().families();
#endif

    if(families.contains("Segoe UI Variable Text"))
    {
        return("Segoe UI Variable Text");
    }

    if(families.contains("Segoe UI Variable"))
    {
        return("Segoe UI Variable");
    }

    return("Segoe UI");
#else
    return(QApplication::font().family());
#endif
}

QString TrapShackTheme::DisplayFontFamily()
{
    return(Get()->display_family);
}

QFont TrapShackTheme::UiFont(qreal point_size, int weight)
{
    QFont font(UiFontFamily());

    font.setPointSizeF(point_size);

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    font.setWeight(static_cast<QFont::Weight>(weight));
#else
    /*-----------------------------------------------------*\
    | Qt5 uses a 0-99 weight scale                          |
    \*-----------------------------------------------------*/
    if(weight >= 700)       font.setWeight(QFont::Bold);
    else if(weight >= 600)  font.setWeight(QFont::DemiBold);
    else if(weight >= 500)  font.setWeight(QFont::Medium);
    else                    font.setWeight(QFont::Normal);
#endif

    font.setStyleStrategy(QFont::PreferAntialias);

    /* Letters keep their own shape and spacing instead of snapping to whole pixels */
    font.setHintingPreference(QFont::PreferNoHinting);

    return(font);
}

/*---------------------------------------------------------*\
| Settings file                                             |
\*---------------------------------------------------------*/
QSettings* TrapShackTheme::Settings()
{
    static QSettings* settings = nullptr;

    if(settings == nullptr)
    {
        filesystem::path ini_path = ResourceManager::get()->GetConfigurationDirectory() / "Interface.ini";

        settings = new QSettings(QString::fromStdWString(ini_path.wstring()), QSettings::IniFormat);
    }

    return(settings);
}

/*---------------------------------------------------------*\
| Apply                                                     |
\*---------------------------------------------------------*/
void TrapShackTheme::ApplyToApplication()
{
    QApplication* app = qobject_cast<QApplication*>(QApplication::instance());

    if(app == nullptr)
    {
        return;
    }

    static bool style_set = false;

    if(!style_set)
    {
        app->setStyle(QStyleFactory::create("Fusion"));
        app->setFont(UiFont(10.0));
        style_set = true;
    }

    /*-----------------------------------------------------*\
    | Dark palette so that anything not covered by the      |
    | style sheet still looks right                         |
    \*-----------------------------------------------------*/
    QPalette palette;

    palette.setColor(QPalette::Window,          Window());
    palette.setColor(QPalette::WindowText,      TextPrimary());
    palette.setColor(QPalette::Base,            SurfaceRaised());
    palette.setColor(QPalette::AlternateBase,   Surface());
    palette.setColor(QPalette::ToolTipBase,     SurfaceRaised());
    palette.setColor(QPalette::ToolTipText,     TextPrimary());
    palette.setColor(QPalette::Text,            TextPrimary());
    palette.setColor(QPalette::Button,          SurfaceRaised());
    palette.setColor(QPalette::ButtonText,      TextPrimary());
    palette.setColor(QPalette::BrightText,      QColor(Qt::white));
    palette.setColor(QPalette::Highlight,       Accent());
    palette.setColor(QPalette::HighlightedText, AccentText());
    palette.setColor(QPalette::Link,            AccentHover());
    palette.setColor(QPalette::PlaceholderText, TextMuted());
    palette.setColor(QPalette::Mid,             Border());
    palette.setColor(QPalette::Dark,            Window());
    palette.setColor(QPalette::Light,           SurfaceHover());

    palette.setColor(QPalette::Disabled, QPalette::Text,       TextMuted());
    palette.setColor(QPalette::Disabled, QPalette::WindowText, TextMuted());
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, TextMuted());

    app->setPalette(palette);
    app->setStyleSheet(BuildStyleSheet());
}

QString TrapShackTheme::BuildStyleSheet() const
{
    QString qss = QString::fromUtf8(R"QSS(
* {
    outline: 0;
}

QMainWindow, QDialog {
    background: {WINDOW};
}

QWidget {
    color: {TEXT};
    selection-background-color: {ACCENT};
    selection-color: {ACCENT_TEXT};
}

QToolTip {
    background: {RAISED};
    color: {TEXT};
    border: 1px solid {BORDER};
    border-radius: 6px;
    padding: 6px 8px;
}

/* ---------- Shell ---------- */

QFrame#Sidebar {
    background: rgba(9, 9, 12, 0.82);
    border: none;
    border-right: 1px solid rgba(255, 255, 255, 0.05);
}

/* A soft accent glow at the top of every page: painted once by Qt,
   costs nothing while idle */
QWidget#PageHost {
    border: none;
}

QStackedWidget#PageStack, QScrollArea#PageScroll, QWidget#PageScrollBody, QWidget#DetailPage,
QScrollArea#PageScroll > QWidget#qt_scrollarea_viewport {
    background: transparent;
    border: none;
}

/* Sidebar status: a quiet panel, text only */
QFrame#SidebarStatus {
    background: rgba(255, 255, 255, 0.035);
    border: 1px solid rgba(255, 255, 255, 0.06);
    border-radius: 12px;
}

QLabel#StatusTitle {
    font-size: 12px;
    font-weight: 600;
    color: {TEXT2};
}

QLabel#StatusDetail {
    font-size: 11px;
    color: {MUTED};
}

QPushButton#StatusAction {
    background: transparent;
    border: none;
    padding: 2px 0px;
    min-height: 0px;
    font-size: 12px;
    font-weight: 600;
    color: {ACCENT};
    text-align: left;
}

QPushButton#StatusAction:hover {
    color: {ACCENT_HOVER};
}

QLabel#PairIcon {
    background: {RAISED};
    color: {TEXT};
    border-radius: 11px;
}

QLabel#PageTitle {
    font-family: "{DISPLAY}";
    font-size: 32px;
    font-weight: 700;
    color: {TEXT};
}

QLabel#PageSubtitle {
    font-size: 14px;
    color: {TEXT2};
}

QLabel#SectionLabel {
    font-size: 11px;
    font-weight: 700;
    color: {MUTED};
}

QLabel#CardTitle {
    font-size: 16px;
    font-weight: 600;
    color: {TEXT};
}

QLabel#CardText, QLabel#Muted {
    font-size: 15px;
    color: {TEXT2};
}

QLabel#Hint {
    font-size: 13px;
    color: {MUTED};
}

QLabel#Value {
    font-size: 12px;
    font-weight: 600;
    color: {TEXT};
    min-width: 34px;
}

QLabel#StatusDot[state="on"]   { background: {SUCCESS}; border-radius: 4px; }
QLabel#StatusDot[state="off"]  { background: {MUTED};   border-radius: 4px; }
QLabel#StatusDot[state="warn"] { background: {WARNING}; border-radius: 4px; }

QFrame#Card QDialog {
    background: transparent;
}

QFrame#Card {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #121212, stop:0.4 #0A0A0A, stop:1 #040404);
    border: 1px solid {BORDER};
    border-radius: 14px;
}

/* Rows that belong together, in a box under what they are about */
QFrame#Group {
    background: transparent;
    border: 1px solid {BORDER};
    border-radius: 11px;
}

QLabel#GroupLabel {
    font-size: 15px;
    font-weight: 600;
    color: {MUTED};
}

QLabel#PanelTitle {
    font-family: "{DISPLAY}";
    font-size: 22px;
    font-weight: 700;
    color: {TEXT};
}

QWidget#PageColumn {
    background: transparent;
}

QFrame#HealthBanner {
    background: rgba(24, 22, 26, 0.85);
    border: 1px solid rgba(245, 165, 36, 0.22);
    border-radius: 14px;
}

QPushButton[variant="link"] {
    background: transparent;
    border: none;
    padding: 2px 0px;
    color: {ACCENT};
    font-weight: 600;
}

QPushButton[variant="link"]:hover {
    color: {ACCENT_HOVER};
}

QLabel#HomeTitle {
    color: #FFFFFF;
    font-family: "{DISPLAY}";
    font-size: 34px;
    font-weight: 800;
}

QLabel#TileTitle {
    color: {TEXT2};
    font-size: 13px;
    font-weight: 600;
}

QLabel#TileIcon {
    color: {ACCENT};
    background: {ACCENT_SOFT};
    border-radius: 8px;
}

QLabel#TileValue {
    color: {TEXT};
    font-family: "{DISPLAY}";
    font-size: 26px;
    font-weight: 700;
}

QLabel#NavSection {
    color: {MUTED};
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 1.4px;
    padding-left: 24px;
}

QFrame#NowPlaying {
    background: rgba(8, 8, 11, 0.88);
    border-top: 1px solid rgba(255, 255, 255, 0.06);
}

QLabel#NowTitle {
    color: {TEXT};
    font-size: 14px;
    font-weight: 700;
}

QLabel#DialogTitle {
    color: {TEXT};
    font-size: 21px;
    font-weight: 700;
}

QTextBrowser#ReleaseNotes {
    background: #0E0E0F;
    border: 1px solid {BORDER};
    border-radius: 12px;
    padding: 10px 12px;
    color: {TEXT2};
    font-size: 13px;
}

QProgressBar#UpdateProgress {
    background: #1A1A1B;
    border: none;
    border-radius: 4px;
}

QProgressBar#UpdateProgress::chunk {
    background: {ACCENT};
    border-radius: 4px;
}

QLabel#HealthMark {
    background: rgba(245, 165, 36, 0.16);
    color: {WARNING};
    border-radius: 12px;
    font-size: 13px;
    font-weight: 800;
}

QFrame#HeroCard {
    background: rgba(20, 20, 26, 0.78);
    border: 1px solid rgba(255, 255, 255, 0.07);
    border-radius: 18px;
}

QLabel#HeroTitle {
    font-family: "{DISPLAY}";
    font-size: 21px;
    font-weight: 700;
    color: {TEXT};
}

QLabel#HeroDetail {
    font-size: 13px;
    color: {TEXT2};
}

QLabel#GroupTitle {
    font-size: 15px;
    font-weight: 650;
    color: {TEXT};
}

QFrame#Divider {
    background: {BORDER};
    border: none;
    min-height: 1px;
    max-height: 1px;
}

QFrame#Banner {
    background: {ACCENT_SOFT};
    border: 1px solid {ACCENT_BORDER};
    border-radius: 12px;
}

/* ---------- Buttons ---------- */

QPushButton, QToolButton {
    background: rgba(255, 255, 255, 0.055);
    color: {TEXT};
    border: 1px solid rgba(255, 255, 255, 0.10);
    border-radius: 10px;
    padding: 8px 18px;
    min-height: 20px;
    font-size: 15px;
    font-weight: 600;
}

QPushButton:hover, QToolButton:hover {
    background: rgba(255, 255, 255, 0.10);
    border-color: rgba(255, 255, 255, 0.18);
}

QPushButton:pressed, QToolButton:pressed {
    background: {SURFACE};
}

QPushButton:disabled, QToolButton:disabled {
    color: {MUTED};
    background: {SURFACE};
    border-color: {BORDER};
}

QPushButton[variant="primary"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 {GROUND}, stop:0.6 {GROUND_LOW}, stop:1 {GROUND});
    color: #FFFFFF;
    border: 1px solid {ACCENT_BORDER};
}

QPushButton[variant="primary"]:hover {
    background: {GROUND};
    border-color: {ACCENT};
}

QPushButton[variant="primary"]:pressed {
    background: {GROUND_LOW};
    border-color: {ACCENT_BORDER};
}

QPushButton[variant="primary"]:disabled {
    background: {RAISED};
    color: {MUTED};
    border-color: {BORDER};
}

QPushButton[variant="ghost"] {
    background: transparent;
    border: 1px solid transparent;
    color: {TEXT2};
}

QPushButton[variant="ghost"]:hover {
    background: {RAISED};
    color: {TEXT};
}

QPushButton[variant="danger"]:hover {
    background: rgba(227, 23, 30, 0.16);
    border-color: rgba(227, 23, 30, 0.55);
    color: #F05252;
}

QPushButton[variant="icon"] {
    padding: 0px;
    min-width: 34px;
    max-width: 34px;
    min-height: 34px;
    max-height: 34px;
    border-radius: 8px;
}

QPushButton[variant="chip"] {
    background: transparent;
    padding: 5px 14px;
    min-height: 18px;
    border-radius: 14px;
    font-size: 12px;
    color: {MUTED};
}

QPushButton[variant="chip"]:checked {
    background: {RAISED};
    border-color: #3C3C3E;
    color: {TEXT};
}

QPushButton[variant="chip"]:checked:hover {
    background: {HOVER};
}

QPushButton::menu-indicator {
    image: none;
    width: 0px;
}

/* ---------- Inputs ---------- */

QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit {
    background: {RAISED};
    color: {TEXT};
    border: 1px solid #2C2C2E;
    border-radius: 10px;
    padding: 8px 12px;
    font-size: 15px;
}

QLineEdit:hover, QSpinBox:hover, QComboBox:hover {
    border-color: #3C3C3E;
}

QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus, QTextEdit:focus {
    border-color: {ACCENT};
}

QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled {
    color: {MUTED};
    background: {SURFACE};
}

QComboBox::drop-down {
    border: none;
    width: 26px;
}

QComboBox::down-arrow {
    image: url(:/images/ui/arrow.png);
    width: 12px;
    height: 12px;
    margin-right: 10px;
}

QToolButton[popupMode="1"] {
    padding-right: 44px;
}

QToolButton::menu-button {
    background: transparent;
    border: none;
    border-left: 1px solid rgba(255, 255, 255, 0.10);
    width: 30px;
}

QToolButton::menu-arrow {
    image: url(:/images/ui/arrow.png);
    width: 12px;
    height: 12px;
}

QComboBox QAbstractItemView {
    background: {RAISED};
    border: 1px solid {BORDER};
    border-radius: 8px;
    padding: 4px;
    selection-background-color: {ACCENT_SOFT};
    selection-color: {TEXT};
}

QSpinBox::up-button, QSpinBox::down-button, QDoubleSpinBox::up-button, QDoubleSpinBox::down-button {
    width: 0px;
    border: none;
}

QCheckBox, QRadioButton {
    spacing: 8px;
    font-size: 15px;
}

QCheckBox::indicator, QRadioButton::indicator, QTableView::indicator {
    width: 18px;
    height: 18px;
    border: 1px solid #3C3C3E;
    background: {RAISED};
}

QCheckBox::indicator, QTableView::indicator { border-radius: 5px; }
QRadioButton::indicator { border-radius: 9px; }

QCheckBox::indicator:hover, QRadioButton::indicator:hover, QTableView::indicator:hover {
    border-color: {ACCENT};
}

QCheckBox::indicator:checked, QRadioButton::indicator:checked, QTableView::indicator:checked {
    background: {ACCENT};
    border-color: {ACCENT};
}

QCheckBox::indicator:checked, QTableView::indicator:checked {
    image: url(:/images/ui/{TICK}.png);
}

QCheckBox::indicator:disabled {
    background: {SURFACE};
    border-color: {BORDER};
}

/* ---------- Sliders ---------- */

QSlider::groove:horizontal {
    height: 6px;
    background: {RAISED};
    border-radius: 3px;
}

QSlider::sub-page:horizontal {
    background: {ACCENT};
    border-radius: 3px;
}

QSlider::add-page:horizontal {
    background: #222224;
    border-radius: 3px;
}

QSlider::handle:horizontal {
    background: #FFFFFF;
    border: 4px solid {ACCENT};
    width: 12px;
    height: 12px;
    margin: -7px 0px;
    border-radius: 10px;
}

QSlider::handle:horizontal:hover {
    border-color: {ACCENT_HOVER};
}

QSlider::sub-page:horizontal:disabled, QSlider::handle:horizontal:disabled {
    background: #3C3C3E;
    border-color: #3C3C3E;
}

/* ---------- Scrolling ---------- */

QScrollArea, QFrame#Card QScrollArea > QWidget, QFrame#Card QScrollArea > QWidget > QWidget#ScrollAreaSettingsWidget {
    background: transparent;
    border: none;
}

QScrollArea#DetailScroll, QScrollArea#DetailScroll > QWidget#qt_scrollarea_viewport, QWidget#DetailHost {
    background: transparent;
}

QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 6px 2px 6px 0px;
}

QScrollBar::handle:vertical {
    background: #1A1A1B;
    border-radius: 3px;
    min-height: 48px;
}

QScrollBar::handle:vertical:hover, QScrollBar::handle:vertical:pressed {
    background: #3C3C3E;
}

QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 0px 4px 2px 4px;
}

QScrollBar::handle:horizontal {
    background: #1A1A1B;
    border-radius: 4px;
    min-width: 40px;
}

QScrollBar::add-line, QScrollBar::sub-line {
    width: 0px;
    height: 0px;
}

QScrollBar::add-page, QScrollBar::sub-page {
    background: transparent;
}

/* ---------- Menus ---------- */

QMenu {
    background: #0B0B0D;
    border: 1px solid {BORDER};
    border-radius: 10px;
    padding: 6px;
}

QMenu::item {
    padding: 7px 26px 7px 12px;
    border-radius: 6px;
    color: {TEXT};
}

QMenu::item:selected {
    background: {ACCENT_SOFT};
}

QMenu::separator {
    height: 1px;
    background: {BORDER};
    margin: 5px 6px;
}

/* ---------- Lists, tables, tabs (advanced pages) ---------- */

QListWidget, QTreeWidget, QTreeView, QTableWidget, QTableView, QListView {
    background: {SURFACE};
    alternate-background-color: {RAISED};
    border: 1px solid {BORDER};
    border-radius: 10px;
    gridline-color: {BORDER};
}

QListWidget::item, QTreeView::item, QTableView::item, QListView::item {
    padding: 4px;
}

/* Each row is a form of its own: all of the row is for it */
QListWidget#deviceList::item {
    padding: 0px;
}

QListWidget::item:selected, QTreeView::item:selected, QTableView::item:selected, QListView::item:selected {
    background: {ACCENT_SOFT};
    color: {TEXT};
}

QHeaderView::section {
    background: {RAISED};
    color: {TEXT2};
    border: none;
    border-bottom: 1px solid {BORDER};
    padding: 6px 8px;
    font-weight: 600;
}

QTabWidget::pane {
    border: 1px solid {BORDER};
    border-radius: 12px;
    background: {SURFACE};
    top: -1px;
}

QTabBar::tab {
    background: transparent;
    color: {TEXT2};
    padding: 8px 14px;
    border: none;
    border-bottom: 2px solid transparent;
}

QTabBar::tab:selected {
    color: {TEXT};
    border-bottom: 2px solid {ACCENT};
}

QTabBar::tab:hover {
    color: {TEXT};
}

QGroupBox {
    background: {SURFACE};
    border: 1px solid {BORDER};
    border-radius: 12px;
    margin-top: 18px;
    padding: 14px 10px 10px 10px;
    font-weight: 600;
}

QGroupBox, QGroupBox QLabel, QTableView, QHeaderView::section {
    font-size: 15px;
}

QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 12px;
    padding: 0px 4px;
    color: {TEXT2};
}

QProgressBar {
    background: {RAISED};
    border: none;
    border-radius: 4px;
    height: 8px;
    text-align: center;
    color: transparent;
}

QProgressBar::chunk {
    background: {ACCENT};
    border-radius: 4px;
}

QMessageBox QLabel {
    font-size: 13px;
}
)QSS");

    qss.replace("{DISPLAY}",        display_family);
    qss.replace("{WINDOW}",         Window().name());
    qss.replace("{SIDEBAR}",        Sidebar().name());
    qss.replace("{SURFACE}",        Surface().name());
    qss.replace("{RAISED}",         SurfaceRaised().name());
    qss.replace("{HOVER}",          SurfaceHover().name());
    qss.replace("{BORDER}",         Border().name());
    qss.replace("{TEXT}",           TextPrimary().name());
    qss.replace("{TEXT2}",          TextSecondary().name());
    qss.replace("{MUTED}",          TextMuted().name());
    qss.replace("{SUCCESS}",        Success().name());
    qss.replace("{WARNING}",        Warning().name());
    qss.replace("{ACCENT_HOVER}",   AccentHover().name());
    qss.replace("{GROUND_LOW}",     AccentGround(accent).darker(200).name());
    qss.replace("{GROUND}",         AccentGround(accent).name());
    qss.replace("{ACCENT_TEXT}",    AccentText().name());
    qss.replace("{TICK}",           AccentText().lightness() > 127 ? "tick" : "tick_dark");
    qss.replace("{ACCENT_SOFT}",    QString("rgba(%1, %2, %3, 0.15)").arg(accent.red()).arg(accent.green()).arg(accent.blue()));
    qss.replace("{ACCENT_BORDER}",  QString("rgba(%1, %2, %3, 0.45)").arg(accent.red()).arg(accent.green()).arg(accent.blue()));
    qss.replace("{ACCENT_GLOW}",    QString("rgba(%1, %2, %3, 0.07)").arg(accent.red()).arg(accent.green()).arg(accent.blue()));
    qss.replace("{ACCENT}",         accent.name());

    return(qss);
}
