#include "thememanager.h"

#include <QApplication>
#include <QColor>
#include <QFontDatabase>
#include <QPalette>
#include <QSettings>

namespace {

struct ThemePalette {
    const char *bg;
    const char *surface;
    const char *surfaceAlt;
    const char *surfaceHover;
    const char *border;
    const char *borderSoft;
    const char *text;
    const char *textMuted;
    const char *textDisabled;
    const char *accent;
    const char *accentHover;
    const char *accentPressed;
    const char *accentSoftBg;
    const char *success;
    const char *successHover;
    const char *danger;
    const char *dangerHover;
    const char *warning;
    const char *tooltipBg;
    const char *tooltipText;
    const char *logBg;
    bool isLight;
};

const ThemePalette kThemes[] = {
    // 0: QtScrcpy Plus Signature (Cyber Cyan & Neon Emerald • by xDiego1st)
    {
        "#0B0F17", "#121A2A", "#182338", "#1F2E48",
        "#243552", "#1B2840", "#F1F5F9", "#94A3B8", "#5B6B84",
        "#38BDF8", "#0EA5E9", "#0284C7", "#122B42",
        "#34D399", "#10B981", "#F43F5E", "#E11D48", "#FBBF24",
        "#0E1626", "#F8FAFC", "#070B12", false
    },
    // 1: Midnight Neon (Cyber Dark)
    {
        "#0B0F19", "#131B2E", "#1A243C", "#22304F",
        "#293856", "#1D2842", "#F1F5F9", "#94A3B8", "#5B6B84",
        "#38BDF8", "#0EA5E9", "#0284C7", "#142A42",
        "#10B981", "#059669", "#EF4444", "#DC2626", "#F59E0B",
        "#0F172A", "#F8FAFC", "#080C14", false
    },
    // 1: Obsidian Emerald (Tactical Pro)
    {
        "#0B110F", "#121D19", "#192823", "#21352E",
        "#284239", "#1B2E28", "#ECFDF5", "#8FAEA2", "#557066",
        "#10B981", "#059669", "#047857", "#102C23",
        "#22C55E", "#16A34A", "#EF4444", "#DC2626", "#F59E0B",
        "#0D1915", "#ECFDF5", "#070C0A", false
    },
    // 2: Crimson Carbon (Esports Dark)
    {
        "#110C0E", "#1B1317", "#261B21", "#34242D",
        "#472E3A", "#2E1F27", "#FFF1F2", "#B899A4", "#715560",
        "#F43F5E", "#E11D48", "#BE123C", "#361420",
        "#10B981", "#059669", "#EF4444", "#DC2626", "#F59E0B",
        "#1C1016", "#FFF1F2", "#0B0709", false
    },
    // 3: Nord Frost (Nordic Dark)
    {
        "#242933", "#2E3440", "#3B4252", "#434C5E",
        "#4C566A", "#384050", "#ECEFF4", "#A7B4C9", "#69758A",
        "#88C0D0", "#70B1C5", "#5E81AC", "#2F4352",
        "#A3BE8C", "#8FAF75", "#BF616A", "#A94E57", "#EBCB8B",
        "#1F242E", "#ECEFF4", "#1D212A", false
    },
    // 4: macOS Light Clean
    {
        "#F3F6FA", "#FFFFFF", "#EEF2F7", "#E2E8F0",
        "#CBD5E1", "#E2E8F0", "#0F172A", "#475569", "#94A3B8",
        "#007AFF", "#0062CC", "#004EA2", "#E6F2FF",
        "#10B981", "#059669", "#EF4444", "#DC2626", "#D97706",
        "#0F172A", "#F8FAFC", "#F8FAFC", true
    }
};

QString buildStyleSheet(const ThemePalette &t)
{
    const QString accentText = t.isLight ? "#FFFFFF" : "#06101B";
    QString qss = QStringLiteral(R"QSS(
* {
    outline: 0;
    font-family: -apple-system, "SF Pro Text", "Inter", "Helvetica Neue", sans-serif;
    font-size: 12.5px;
}

QWidget, QDialog, QMainWindow {
    background-color: %BG%;
    color: %TEXT%;
}

QLabel {
    background: transparent;
    color: %TEXT%;
}

QLabel[role="title"] {
    font-size: 16px;
    font-weight: 700;
    color: %TEXT%;
}

QLabel[role="subtitle"] {
    font-size: 11.5px;
    color: %MUTED%;
}

QLabel[role="badge"] {
    background-color: %ACCENT_SOFT%;
    color: %ACCENT%;
    border: 1px solid %ACCENT%;
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 11px;
    font-weight: 600;
}

QLabel[role="section"] {
    font-size: 11px;
    font-weight: 700;
    color: %ACCENT%;
    letter-spacing: 0.6px;
}

QLabel[role="hint"] {
    font-size: 11.5px;
    color: %MUTED%;
}

QLabel:disabled, QCheckBox:disabled, QRadioButton:disabled,
QGroupBox:disabled, QMenu::item:disabled {
    color: %DISABLED%;
}

/* Header bar container */
QFrame#studioHeaderBar {
    background-color: %SURFACE%;
    border: 1px solid %BORDER%;
    border-radius: 12px;
}

QFrame[card="true"] {
    background-color: %SURFACE%;
    border: 1px solid %BORDER%;
    border-radius: 10px;
}

/* Cards / GroupBoxes */
QGroupBox {
    background-color: %SURFACE%;
    border: 1px solid %BORDER%;
    border-radius: 10px;
    margin-top: 18px;
    padding: 16px 12px 12px 12px;
    font-weight: 600;
}

QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 12px;
    top: 3px;
    padding: 2px 8px;
    color: %ACCENT%;
    background-color: %SURFACE%;
    border-radius: 4px;
    font-size: 11.5px;
    font-weight: 700;
}

/* Tabs */
QTabWidget::pane {
    border: 1px solid %BORDER%;
    border-radius: 10px;
    background-color: %BG%;
    top: -1px;
    padding: 10px;
}

QTabWidget::tab-bar {
    alignment: left;
    left: 4px;
}

QTabBar::tab {
    background-color: %SURFACE%;
    color: %MUTED%;
    border: 1px solid %BORDER%;
    border-bottom: none;
    border-top-left-radius: 8px;
    border-top-right-radius: 8px;
    padding: 8px 14px;
    margin-right: 5px;
    font-weight: 600;
    min-width: 72px;
}

QTabBar::tab:hover {
    background-color: %SURFACE_HOVER%;
    color: %TEXT%;
}

QTabBar::tab:selected {
    background-color: %ACCENT_SOFT%;
    color: %ACCENT%;
    border-color: %ACCENT%;
}

/* Inputs */
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
    min-height: 30px;
    color: %TEXT%;
    background-color: %SURFACE_ALT%;
    border: 1px solid %BORDER%;
    border-radius: 7px;
    padding: 3px 10px;
    selection-background-color: %ACCENT%;
    selection-color: %ACCENT_TEXT%;
}

QLineEdit:hover, QSpinBox:hover, QDoubleSpinBox:hover, QComboBox:hover {
    border-color: %ACCENT%;
}

QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
    border: 1.5px solid %ACCENT%;
    background-color: %SURFACE%;
}

QComboBox {
    padding-right: 26px;
}

QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: top right;
    width: 24px;
    border: none;
}

QComboBox::down-arrow {
    image: url(:/qss/psblack/combo_down_arrow.svg);
    width: 10px;
    height: 10px;
}

QSpinBox::up-button, QDoubleSpinBox::up-button {
    subcontrol-origin: border;
    subcontrol-position: top right;
    width: 20px;
    border: none;
}

QSpinBox::down-button, QDoubleSpinBox::down-button {
    subcontrol-origin: border;
    subcontrol-position: bottom right;
    width: 20px;
    border: none;
}

QSpinBox::up-arrow, QDoubleSpinBox::up-arrow {
    image: url(:/qss/psblack/spin_up_arrow.svg);
    width: 8px;
    height: 8px;
}

QSpinBox::down-arrow, QDoubleSpinBox::down-arrow {
    image: url(:/qss/psblack/combo_down_arrow.svg);
    width: 8px;
    height: 8px;
}

QComboBox QAbstractItemView {
    background-color: %SURFACE%;
    color: %TEXT%;
    border: 1px solid %BORDER%;
    border-radius: 8px;
    padding: 4px;
    selection-background-color: %ACCENT_SOFT%;
    selection-color: %ACCENT%;
}

/* Console Log & List */
QTextEdit, QPlainTextEdit {
    background-color: %LOG_BG%;
    color: %TEXT%;
    border: 1px solid %BORDER%;
    border-radius: 8px;
    padding: 6px;
    font-family: "SF Mono", "Menlo", "Monaco", monospace;
    font-size: 11.5px;
}

QListWidget {
    background-color: %SURFACE_ALT%;
    color: %TEXT%;
    border: 1px solid %BORDER%;
    border-radius: 8px;
    padding: 4px;
}

QListWidget::item {
    padding: 6px 8px;
    border-radius: 6px;
    margin: 1px 0;
}

QListWidget::item:hover {
    background-color: %SURFACE_HOVER%;
}

QListWidget::item:selected {
    background-color: %ACCENT_SOFT%;
    color: %ACCENT%;
    font-weight: 600;
}

/* Studio Tables */
QTableWidget {
    background-color: %SURFACE_ALT%;
    alternate-background-color: %SURFACE%;
    color: %TEXT%;
    border: 1px solid %BORDER%;
    border-radius: 8px;
    gridline-color: %BORDER_SOFT%;
    selection-background-color: %ACCENT_SOFT%;
    selection-color: %ACCENT%;
}

QTableWidget::item {
    padding: 6px 10px;
    border-bottom: 1px solid %BORDER_SOFT%;
}

QTableWidget::item:hover {
    background-color: %SURFACE_HOVER%;
}

QTableWidget::item:selected {
    background-color: %ACCENT_SOFT%;
    color: %ACCENT%;
    font-weight: 600;
}

QHeaderView::section {
    background-color: %SURFACE%;
    color: %MUTED%;
    border: none;
    border-bottom: 1px solid %BORDER%;
    border-right: 1px solid %BORDER_SOFT%;
    padding: 7px 10px;
    font-size: 11px;
    font-weight: 700;
}

QHeaderView::section:last {
    border-right: none;
}

QTableCornerButton::section {
    background-color: %SURFACE%;
    border: none;
}

/* Buttons */
QPushButton {
    min-height: 30px;
    color: %TEXT%;
    background-color: %SURFACE_ALT%;
    border: 1px solid %BORDER%;
    border-radius: 7px;
    padding: 5px 12px;
    font-weight: 600;
}

QPushButton:hover {
    background-color: %SURFACE_HOVER%;
    border-color: %ACCENT%;
}

QPushButton:pressed {
    background-color: %ACCENT_SOFT%;
}

QPushButton:disabled {
    color: %DISABLED%;
    border-color: %BORDER_SOFT%;
}

QPushButton[btnRole="primary"] {
    background-color: %ACCENT%;
    color: %ACCENT_TEXT%;
    border: 1px solid %ACCENT%;
    font-weight: 700;
}

QPushButton[btnRole="primary"]:hover {
    background-color: %ACCENT_HOVER%;
    border-color: %ACCENT_HOVER%;
}

QPushButton[btnRole="primary"]:pressed {
    background-color: %ACCENT_PRESSED%;
}

QPushButton[btnRole="success"] {
    background-color: %SUCCESS%;
    color: #FFFFFF;
    border: 1px solid %SUCCESS%;
    font-weight: 700;
}

QPushButton[btnRole="success"]:hover {
    background-color: %SUCCESS_HOVER%;
}

QPushButton[btnRole="danger"] {
    background-color: %DANGER%;
    color: #FFFFFF;
    border: 1px solid %DANGER%;
    font-weight: 700;
}

QPushButton[btnRole="danger"]:hover {
    background-color: %DANGER_HOVER%;
}

QPushButton[btnRole="chip"] {
    background-color: %ACCENT_SOFT%;
    color: %ACCENT%;
    border: 1px solid %BORDER%;
    border-radius: 14px;
    padding: 3px 11px;
    font-size: 11.5px;
    min-height: 24px;
}

QPushButton[btnRole="chip"]:hover {
    border-color: %ACCENT%;
    background-color: %SURFACE_HOVER%;
}

/* Checkboxes */
QCheckBox {
    spacing: 8px;
    color: %TEXT%;
    padding: 3px 2px;
}

QCheckBox::indicator {
    width: 17px;
    height: 17px;
    border-radius: 4px;
    border: 1.5px solid %BORDER%;
    background-color: %SURFACE_ALT%;
}

QCheckBox::indicator:hover {
    border-color: %ACCENT%;
}

QCheckBox::indicator:checked {
    background-color: %ACCENT%;
    border-color: %ACCENT%;
    image: url(:/qss/psblack/checkbox_checked.png);
}

/* Sliders */
QSlider::groove:horizontal {
    height: 6px;
    background: %SURFACE_ALT%;
    border: 1px solid %BORDER%;
    border-radius: 3px;
}

QSlider::sub-page:horizontal {
    background: %ACCENT%;
    border-radius: 3px;
}

QSlider::handle:horizontal {
    background: %ACCENT%;
    border: 2px solid %SURFACE%;
    width: 16px;
    height: 16px;
    margin: -6px 0;
    border-radius: 8px;
}

/* ScrollAreas & ScrollBars */
QScrollArea {
    background: transparent;
    border: none;
}

QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 2px;
}

QScrollBar::handle:vertical {
    background: %BORDER%;
    border-radius: 4px;
    min-height: 24px;
}

QScrollBar::handle:vertical:hover {
    background: %ACCENT%;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    height: 0;
    width: 0;
}

QScrollBar:horizontal {
    background: transparent;
    height: 8px;
    margin: 2px;
}

QScrollBar::handle:horizontal {
    background: %BORDER%;
    border-radius: 4px;
    min-width: 24px;
}

/* Rich Styled Tooltips */
QToolTip {
    background-color: %TOOLTIP_BG%;
    color: %TOOLTIP_TEXT%;
    border: 1px solid %ACCENT%;
    border-radius: 8px;
    padding: 8px 10px;
    font-size: 12px;
}

QMenu {
    background-color: %SURFACE%;
    color: %TEXT%;
    border: 1px solid %BORDER%;
    border-radius: 8px;
    padding: 4px;
}

QMenu::item {
    padding: 6px 14px;
    border-radius: 5px;
}

QMenu::item:selected {
    background-color: %ACCENT_SOFT%;
    color: %ACCENT%;
}

/* Floating Stream Toolbar (ToolForm) */
QWidget#ToolForm {
    background: transparent;
}

QFrame#toolContainer {
    background-color: %SURFACE%;
    border: 1px solid %BORDER%;
    border-radius: 10px;
}

QLabel#toolDragGrip {
    color: %MUTED%;
    font-size: 10px;
    letter-spacing: 2px;
    background: transparent;
    padding: 0px;
}

QScrollArea#toolScrollArea, QWidget#toolGridHost {
    background: transparent;
    border: none;
}

QScrollArea#toolScrollArea QScrollBar:vertical {
    width: 4px;
    margin: 2px 0px;
}

QPushButton[toolIcon="true"] {
    font-family: "FontAwesome";
    font-size: 14px;
    font-weight: normal;
    min-width: 30px;
    max-width: 30px;
    min-height: 30px;
    max-height: 30px;
    padding: 0px;
    margin: 0px;
    border-radius: 7px;
    background-color: %SURFACE_ALT%;
    color: %TEXT%;
    border: 1px solid %BORDER_SOFT%;
}

QPushButton[toolIcon="true"]:hover {
    background-color: %ACCENT_SOFT%;
    color: %ACCENT%;
    border: 1px solid %ACCENT%;
}

QPushButton[toolIcon="true"]:pressed {
    background-color: %ACCENT%;
    color: %ACCENT_TEXT%;
    border: 1px solid %ACCENT%;
}

QPushButton[toolIcon="true"][toolActive="true"] {
    background-color: %ACCENT_SOFT%;
    color: %ACCENT%;
    border: 1px solid %ACCENT%;
}

QPushButton[toolIcon="true"][toolHost="true"] {
    background-color: %DANGER%;
    color: #FFFFFF;
    border: 1px solid %DANGER%;
}

QPushButton[toolIcon="true"][toolWarn="true"] {
    background-color: %SURFACE_ALT%;
    color: #F59E0B;
    border: 1px solid #F59E0B;
}
)QSS");

    qss.replace("%BG%", t.bg);
    qss.replace("%SURFACE%", t.surface);
    qss.replace("%SURFACE_ALT%", t.surfaceAlt);
    qss.replace("%SURFACE_HOVER%", t.surfaceHover);
    qss.replace("%BORDER%", t.border);
    qss.replace("%BORDER_SOFT%", t.borderSoft);
    qss.replace("%TEXT%", t.text);
    qss.replace("%MUTED%", t.textMuted);
    qss.replace("%DISABLED%", t.textDisabled);
    qss.replace("%ACCENT%", t.accent);
    qss.replace("%ACCENT_HOVER%", t.accentHover);
    qss.replace("%ACCENT_PRESSED%", t.accentPressed);
    qss.replace("%ACCENT_SOFT%", t.accentSoftBg);
    qss.replace("%ACCENT_TEXT%", accentText);
    qss.replace("%SUCCESS%", t.success);
    qss.replace("%SUCCESS_HOVER%", t.successHover);
    qss.replace("%DANGER%", t.danger);
    qss.replace("%DANGER_HOVER%", t.dangerHover);
    qss.replace("%TOOLTIP_BG%", t.tooltipBg);
    qss.replace("%TOOLTIP_TEXT%", t.tooltipText);
    qss.replace("%LOG_BG%", t.logBg);
    return qss;
}

} // namespace

QStringList ThemeManager::themeNames()
{
    return {
        QStringLiteral("QtScrcpy Plus (Cyber Cyan)"),
        QStringLiteral("Midnight Neon"),
        QStringLiteral("Obsidian Emerald"),
        QStringLiteral("Crimson Carbon"),
        QStringLiteral("Nord Frost"),
        QStringLiteral("macOS Light")
    };
}

int ThemeManager::savedThemeIndex()
{
    QSettings settings(QStringLiteral("xDiego1st"), QStringLiteral("QtScrcpyPlusUI"));
    int idx = settings.value(QStringLiteral("themeIndex"), static_cast<int>(QtScrcpyPlusSignature)).toInt();
    if (idx < 0 || idx >= static_cast<int>(sizeof(kThemes) / sizeof(kThemes[0]))) {
        idx = 0;
    }
    return idx;
}

void ThemeManager::saveThemeIndex(int index)
{
    QSettings settings(QStringLiteral("xDiego1st"), QStringLiteral("QtScrcpyPlusUI"));
    settings.setValue(QStringLiteral("themeIndex"), index);
}

void ThemeManager::applyTheme(int index)
{
    static bool s_faLoaded = false;
    if (!s_faLoaded) {
        QFontDatabase::addApplicationFont(QStringLiteral(":/font/fontawesome-webfont.ttf"));
        s_faLoaded = true;
    }
    const int count = static_cast<int>(sizeof(kThemes) / sizeof(kThemes[0]));
    if (index < 0 || index >= count) {
        index = 0;
    }
    const ThemePalette &t = kThemes[index];

    QPalette pal;
    pal.setColor(QPalette::Window, QColor(t.bg));
    pal.setColor(QPalette::WindowText, QColor(t.text));
    pal.setColor(QPalette::Base, QColor(t.surfaceAlt));
    pal.setColor(QPalette::AlternateBase, QColor(t.surface));
    pal.setColor(QPalette::Text, QColor(t.text));
    pal.setColor(QPalette::Button, QColor(t.surfaceAlt));
    pal.setColor(QPalette::ButtonText, QColor(t.text));
    pal.setColor(QPalette::Highlight, QColor(t.accent));
    pal.setColor(QPalette::HighlightedText, QColor(t.isLight ? "#FFFFFF" : "#06101B"));
    pal.setColor(QPalette::ToolTipBase, QColor(t.tooltipBg));
    pal.setColor(QPalette::ToolTipText, QColor(t.tooltipText));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(t.textDisabled));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(t.textDisabled));

    qApp->setPalette(pal);
    qApp->setStyleSheet(buildStyleSheet(t));
}
