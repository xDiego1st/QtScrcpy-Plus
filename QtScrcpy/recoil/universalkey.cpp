#include "universalkey.h"
#include "i18n.h"

#include <QHash>
#include <QMetaEnum>
#include <QStyle>
#include <cmath>

namespace UniversalInput {

QString tokenFromQtKey(int qtKey, Qt::KeyboardModifiers mods)
{
    const bool keypad = mods.testFlag(Qt::KeypadModifier);
    if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z) {
        return QString(QChar('A' + (qtKey - Qt::Key_A)));
    }
    if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9) {
        const QString d = QString::number(qtKey - Qt::Key_0);
        return keypad ? (QStringLiteral("NUM") + d) : d;
    }
    if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F24) {
        return QStringLiteral("F%1").arg(qtKey - Qt::Key_F1 + 1);
    }

    switch (qtKey) {
    case Qt::Key_Minus: return keypad ? QStringLiteral("NUM-") : QStringLiteral("-");
    case Qt::Key_Equal: return keypad ? QStringLiteral("NUM=") : QStringLiteral("=");
    case Qt::Key_Plus: return keypad ? QStringLiteral("NUM+") : QStringLiteral("+");
    case Qt::Key_Asterisk: return keypad ? QStringLiteral("NUM*") : QStringLiteral("*");
    case Qt::Key_Slash: return keypad ? QStringLiteral("NUM/") : QStringLiteral("/");
    case Qt::Key_Period: return keypad ? QStringLiteral("NUM.") : QStringLiteral(".");
    case Qt::Key_BracketLeft: return QStringLiteral("[");
    case Qt::Key_BracketRight: return QStringLiteral("]");
    case Qt::Key_Backslash: return QStringLiteral("\\");
    case Qt::Key_Semicolon: return QStringLiteral(";");
    case Qt::Key_Apostrophe: return QStringLiteral("'");
    case Qt::Key_Comma: return QStringLiteral(",");
    case Qt::Key_QuoteLeft:
    case Qt::Key_AsciiTilde: return QStringLiteral("~");
    case Qt::Key_Space: return QStringLiteral("SPACE");
    case Qt::Key_Tab:
    case Qt::Key_Backtab: return QStringLiteral("TAB");
    case Qt::Key_CapsLock: return QStringLiteral("CAPSLOCK");
    case Qt::Key_Shift: return QStringLiteral("SHIFT");
    case Qt::Key_Alt: return QStringLiteral("ALT");
#ifdef Q_OS_MACOS
    case Qt::Key_Control: return QStringLiteral("CMD");
    case Qt::Key_Meta: return QStringLiteral("CTRL");
#else
    case Qt::Key_Control: return QStringLiteral("CTRL");
    case Qt::Key_Meta: return QStringLiteral("META");
#endif
    case Qt::Key_Return: return QStringLiteral("ENTER");
    case Qt::Key_Enter: return QStringLiteral("NUMENTER");
    case Qt::Key_Escape: return QStringLiteral("ESC");
    case Qt::Key_Backspace: return QStringLiteral("BACKSPACE");
    case Qt::Key_Delete: return QStringLiteral("DELETE");
    case Qt::Key_Insert: return QStringLiteral("INSERT");
    case Qt::Key_Home: return QStringLiteral("HOME");
    case Qt::Key_End: return QStringLiteral("END");
    case Qt::Key_PageUp: return QStringLiteral("PGUP");
    case Qt::Key_PageDown: return QStringLiteral("PGDN");
    case Qt::Key_Up: return QStringLiteral("UP");
    case Qt::Key_Down: return QStringLiteral("DOWN");
    case Qt::Key_Left: return QStringLiteral("LEFT");
    case Qt::Key_Right: return QStringLiteral("RIGHT");
    default:
        break;
    }

    const QMetaEnum meta = QMetaEnum::fromType<Qt::Key>();
    if (const char *kname = meta.valueToKey(qtKey)) {
        QString s = QString::fromLatin1(kname);
        if (s.startsWith(QStringLiteral("Key_"))) s = s.mid(4);
        return s.toUpper();
    }
    return QString();
}

QString keymapNameFromQtKey(int qtKey)
{
    const QMetaEnum meta = QMetaEnum::fromType<Qt::Key>();
    if (const char *kname = meta.valueToKey(qtKey)) {
        return QString::fromLatin1(kname);
    }
    return QString();
}

QString tokenFromMouseButton(Qt::MouseButton btn)
{
    switch (btn) {
    case Qt::LeftButton: return QStringLiteral("LMB");
    case Qt::RightButton: return QStringLiteral("RMB");
    case Qt::MiddleButton: return QStringLiteral("MMB");
    case Qt::BackButton: return QStringLiteral("MB4");
    case Qt::ForwardButton: return QStringLiteral("MB5");
    case Qt::TaskButton: return QStringLiteral("MB6");
    case Qt::ExtraButton4: return QStringLiteral("MB7");
    case Qt::ExtraButton5: return QStringLiteral("MB8");
    case Qt::ExtraButton6: return QStringLiteral("MB9");
    case Qt::ExtraButton7: return QStringLiteral("MB10");
    case Qt::ExtraButton8: return QStringLiteral("MB11");
    case Qt::ExtraButton9: return QStringLiteral("MB12");
    case Qt::ExtraButton10: return QStringLiteral("MB13");
    case Qt::ExtraButton11: return QStringLiteral("MB14");
    case Qt::ExtraButton12: return QStringLiteral("MB15");
    case Qt::ExtraButton13: return QStringLiteral("MB16");
    case Qt::ExtraButton14: return QStringLiteral("MB17");
    case Qt::ExtraButton15: return QStringLiteral("MB18");
    case Qt::ExtraButton16: return QStringLiteral("MB19");
    case Qt::ExtraButton17: return QStringLiteral("MB20");
    case Qt::ExtraButton18: return QStringLiteral("MB21");
    case Qt::ExtraButton19: return QStringLiteral("MB22");
    case Qt::ExtraButton20: return QStringLiteral("MB23");
    case Qt::ExtraButton21: return QStringLiteral("MB24");
    case Qt::ExtraButton22: return QStringLiteral("MB25");
    case Qt::ExtraButton23: return QStringLiteral("MB26");
    case Qt::ExtraButton24: return QStringLiteral("MB27");
    default: return QString();
    }
}

QString keymapNameFromMouseButton(Qt::MouseButton btn)
{
    switch (btn) {
    case Qt::LeftButton: return QStringLiteral("LeftButton");
    case Qt::RightButton: return QStringLiteral("RightButton");
    case Qt::MiddleButton: return QStringLiteral("MiddleButton");
    case Qt::BackButton: return QStringLiteral("XButton1");
    case Qt::ForwardButton: return QStringLiteral("XButton2");
    case Qt::TaskButton: return QStringLiteral("ExtraButton3");
    default: break;
    }
    const QMetaEnum meta = QMetaEnum::fromType<Qt::MouseButtons>();
    if (const char *bname = meta.valueToKey(static_cast<int>(btn))) {
        return QString::fromLatin1(bname);
    }
    return QString();
}

QString tokenFromWheelDir(int dir)
{
    switch (dir) {
    case 1: return QStringLiteral("WHEELUP");
    case 2: return QStringLiteral("WHEELDOWN");
    case 3: return QStringLiteral("WHEELLEFT");
    case 4: return QStringLiteral("WHEELRIGHT");
    default: return QString();
    }
}

QString keymapNameFromWheelDir(int dir)
{
    switch (dir) {
    case 1: return QStringLiteral("WheelUp");
    case 2: return QStringLiteral("WheelDown");
    case 3: return QStringLiteral("WheelLeft");
    case 4: return QStringLiteral("WheelRight");
    default: return QString();
    }
}

Qt::MouseButton mouseButtonFromToken(const QString &token)
{
    const QString k = token.trimmed().toUpper();
    if (k == QStringLiteral("LMB") || k == QStringLiteral("LEFT") || k == QStringLiteral("MB1")) return Qt::LeftButton;
    if (k == QStringLiteral("RMB") || k == QStringLiteral("RIGHT") || k == QStringLiteral("MB2")) return Qt::RightButton;
    if (k == QStringLiteral("MMB") || k == QStringLiteral("MIDDLE") || k == QStringLiteral("MB3")) return Qt::MiddleButton;
    if (k == QStringLiteral("MB4") || k == QStringLiteral("XBUTTON1")) return Qt::BackButton;
    if (k == QStringLiteral("MB5") || k == QStringLiteral("XBUTTON2")) return Qt::ForwardButton;
    if (k == QStringLiteral("MB6") || k == QStringLiteral("EXTRABUTTON3")) return Qt::TaskButton;
    if (k.startsWith(QStringLiteral("MB"))) {
        bool ok = false;
        const int n = k.mid(2).toInt(&ok);
        if (ok && n >= 4 && n <= 27) {
            return static_cast<Qt::MouseButton>(1 << (n - 1));
        }
    }
    return Qt::NoButton;
}

int qtKeyFromToken(const QString &token)
{
    const QString k = token.trimmed().toUpper();
    if (k.isEmpty() || k == QStringLiteral("NONE")) return 0;
    if (k.size() == 1) {
        const QChar c = k.at(0);
        if (c >= QLatin1Char('A') && c <= QLatin1Char('Z')) return Qt::Key_A + (c.unicode() - 'A');
        if (c >= QLatin1Char('0') && c <= QLatin1Char('9')) return Qt::Key_0 + (c.unicode() - '0');
    }
    if (k.startsWith(QLatin1Char('F')) && k.size() <= 3) {
        bool ok = false;
        const int fn = k.mid(1).toInt(&ok);
        if (ok && fn >= 1 && fn <= 24) return Qt::Key_F1 + (fn - 1);
    }
    if (k.startsWith(QStringLiteral("NUM")) && k.size() == 4) {
        const QChar c = k.at(3);
        if (c >= QLatin1Char('0') && c <= QLatin1Char('9')) return Qt::Key_0 + (c.unicode() - '0');
    }
    if (k == QStringLiteral("-") || k == QStringLiteral("NUM-")) return Qt::Key_Minus;
    if (k == QStringLiteral("=") || k == QStringLiteral("NUM=")) return Qt::Key_Equal;
    if (k == QStringLiteral("+") || k == QStringLiteral("NUM+")) return Qt::Key_Plus;
    if (k == QStringLiteral("*") || k == QStringLiteral("NUM*")) return Qt::Key_Asterisk;
    if (k == QStringLiteral("/") || k == QStringLiteral("NUM/")) return Qt::Key_Slash;
    if (k == QStringLiteral(".") || k == QStringLiteral("NUM.")) return Qt::Key_Period;
    if (k == QStringLiteral("[")) return Qt::Key_BracketLeft;
    if (k == QStringLiteral("]")) return Qt::Key_BracketRight;
    if (k == QStringLiteral("\\")) return Qt::Key_Backslash;
    if (k == QStringLiteral(";")) return Qt::Key_Semicolon;
    if (k == QStringLiteral("'")) return Qt::Key_Apostrophe;
    if (k == QStringLiteral(",")) return Qt::Key_Comma;
    if (k == QStringLiteral("~")) return Qt::Key_QuoteLeft;
    if (k == QStringLiteral("SPACE")) return Qt::Key_Space;
    if (k == QStringLiteral("TAB")) return Qt::Key_Tab;
    if (k == QStringLiteral("CAPSLOCK")) return Qt::Key_CapsLock;
    if (k == QStringLiteral("SHIFT")) return Qt::Key_Shift;
    if (k == QStringLiteral("ALT")) return Qt::Key_Alt;
#ifdef Q_OS_MACOS
    if (k == QStringLiteral("CMD")) return Qt::Key_Control;
    if (k == QStringLiteral("CTRL")) return Qt::Key_Meta;
#else
    if (k == QStringLiteral("CTRL")) return Qt::Key_Control;
    if (k == QStringLiteral("META")) return Qt::Key_Meta;
#endif
    if (k == QStringLiteral("ENTER")) return Qt::Key_Return;
    if (k == QStringLiteral("NUMENTER")) return Qt::Key_Enter;
    if (k == QStringLiteral("ESC")) return Qt::Key_Escape;
    if (k == QStringLiteral("BACKSPACE")) return Qt::Key_Backspace;
    if (k == QStringLiteral("DELETE")) return Qt::Key_Delete;
    if (k == QStringLiteral("INSERT")) return Qt::Key_Insert;
    if (k == QStringLiteral("HOME")) return Qt::Key_Home;
    if (k == QStringLiteral("END")) return Qt::Key_End;
    if (k == QStringLiteral("PGUP")) return Qt::Key_PageUp;
    if (k == QStringLiteral("PGDN")) return Qt::Key_PageDown;
    if (k == QStringLiteral("UP")) return Qt::Key_Up;
    if (k == QStringLiteral("DOWN")) return Qt::Key_Down;
    if (k == QStringLiteral("LEFT")) return Qt::Key_Left;
    if (k == QStringLiteral("RIGHT")) return Qt::Key_Right;

    const QMetaEnum meta = QMetaEnum::fromType<Qt::Key>();
    for (int i = 0; i < meta.keyCount(); ++i) {
        QString nm = QString::fromLatin1(meta.key(i));
        if (nm.startsWith(QStringLiteral("Key_"))) nm = nm.mid(4);
        if (nm.compare(k, Qt::CaseInsensitive) == 0) {
            return meta.value(i);
        }
    }
    return 0;
}

QString shortLabelFromKeymapName(const QString &keymapName)
{
    const QString s = keymapName.trimmed();
    if (s.isEmpty()) return QStringLiteral("NONE");
    const QString u = s.toUpper();
    if (u == QStringLiteral("LEFTBUTTON")) return QStringLiteral("LMB");
    if (u == QStringLiteral("RIGHTBUTTON")) return QStringLiteral("RMB");
    if (u == QStringLiteral("MIDDLEBUTTON")) return QStringLiteral("MMB");
    if (u == QStringLiteral("XBUTTON1") || u == QStringLiteral("BACKBUTTON")) return QStringLiteral("MB4");
    if (u == QStringLiteral("XBUTTON2") || u == QStringLiteral("FORWARDBUTTON")) return QStringLiteral("MB5");
    if (u == QStringLiteral("TASKBUTTON") || u == QStringLiteral("EXTRABUTTON3")) return QStringLiteral("MB6");
    if (u.startsWith(QStringLiteral("EXTRABUTTON"))) {
        bool ok = false;
        const int idx = u.mid(11).toInt(&ok);
        if (ok && idx >= 1) return QStringLiteral("MB%1").arg(idx + 3);
    }
    if (u == QStringLiteral("WHEELUP")) return QStringLiteral("WH▲");
    if (u == QStringLiteral("WHEELDOWN")) return QStringLiteral("WH▼");
    if (u == QStringLiteral("WHEELLEFT")) return QStringLiteral("WH◀");
    if (u == QStringLiteral("WHEELRIGHT")) return QStringLiteral("WH▶");
    if (u == QStringLiteral("KEY_QUOTELEFT")) return QStringLiteral("~");
    if (u == QStringLiteral("KEY_MINUS")) return QStringLiteral("-");
    if (u == QStringLiteral("KEY_EQUAL")) return QStringLiteral("=");
    if (u == QStringLiteral("KEY_BRACKETLEFT")) return QStringLiteral("[");
    if (u == QStringLiteral("KEY_BRACKETRIGHT")) return QStringLiteral("]");
    if (u == QStringLiteral("KEY_BACKSLASH")) return QStringLiteral("\\");
    if (u == QStringLiteral("KEY_SEMICOLON")) return QStringLiteral(";");
    if (u == QStringLiteral("KEY_APOSTROPHE")) return QStringLiteral("'");
    if (u == QStringLiteral("KEY_COMMA")) return QStringLiteral(",");
    if (u == QStringLiteral("KEY_PERIOD")) return QStringLiteral(".");
    if (u == QStringLiteral("KEY_SLASH")) return QStringLiteral("/");
    if (u == QStringLiteral("KEY_SPACE")) return QStringLiteral("SPC");
    if (u == QStringLiteral("KEY_CAPSLOCK")) return QStringLiteral("CAPS");
    if (u == QStringLiteral("KEY_CONTROL")) return QStringLiteral("CTRL");
    if (u == QStringLiteral("KEY_META")) return QStringLiteral("MCTRL");
    if (u == QStringLiteral("KEY_SHIFT")) return QStringLiteral("SHF");
    if (u == QStringLiteral("KEY_ALT")) return QStringLiteral("ALT");
    if (u == QStringLiteral("KEY_ESCAPE")) return QStringLiteral("ESC");
    if (u == QStringLiteral("KEY_RETURN") || u == QStringLiteral("KEY_ENTER")) return QStringLiteral("ENT");
    if (u == QStringLiteral("KEY_BACKSPACE")) return QStringLiteral("BS");
    if (u == QStringLiteral("KEY_DELETE")) return QStringLiteral("DEL");
    if (u == QStringLiteral("KEY_INSERT")) return QStringLiteral("INS");
    if (u == QStringLiteral("KEY_PAGEUP")) return QStringLiteral("PGUP");
    if (u == QStringLiteral("KEY_PAGEDOWN")) return QStringLiteral("PGDN");
    if (s.startsWith(QStringLiteral("Key_"))) return s.mid(4).toUpper();
    return u;
}

#ifdef Q_OS_MACOS
int macKeycodeFromToken(const QString &token)
{
    static const QHash<QString, int> kMap = {
        // Letters A-Z (Carbon HIToolbox/Events.h)
        {QStringLiteral("A"), 0x00}, {QStringLiteral("S"), 0x01}, {QStringLiteral("D"), 0x02},
        {QStringLiteral("F"), 0x03}, {QStringLiteral("H"), 0x04}, {QStringLiteral("G"), 0x05},
        {QStringLiteral("Z"), 0x06}, {QStringLiteral("X"), 0x07}, {QStringLiteral("C"), 0x08},
        {QStringLiteral("V"), 0x09}, {QStringLiteral("B"), 0x0B}, {QStringLiteral("Q"), 0x0C},
        {QStringLiteral("W"), 0x0D}, {QStringLiteral("E"), 0x0E}, {QStringLiteral("R"), 0x0F},
        {QStringLiteral("Y"), 0x10}, {QStringLiteral("T"), 0x11}, {QStringLiteral("O"), 0x1F},
        {QStringLiteral("U"), 0x20}, {QStringLiteral("I"), 0x22}, {QStringLiteral("P"), 0x23},
        {QStringLiteral("L"), 0x25}, {QStringLiteral("J"), 0x26}, {QStringLiteral("K"), 0x28},
        {QStringLiteral("N"), 0x2D}, {QStringLiteral("M"), 0x2E},

        // Top-row digits 0-9
        {QStringLiteral("1"), 0x12}, {QStringLiteral("2"), 0x13}, {QStringLiteral("3"), 0x14},
        {QStringLiteral("4"), 0x15}, {QStringLiteral("6"), 0x16}, {QStringLiteral("5"), 0x17},
        {QStringLiteral("9"), 0x19}, {QStringLiteral("7"), 0x1A}, {QStringLiteral("8"), 0x1C},
        {QStringLiteral("0"), 0x1D},

        // Punctuation & symbols
        {QStringLiteral("="), 0x18}, {QStringLiteral("-"), 0x1B}, {QStringLiteral("]"), 0x1E},
        {QStringLiteral("["), 0x21}, {QStringLiteral("'"), 0x27}, {QStringLiteral(";"), 0x29},
        {QStringLiteral("\\"), 0x2A}, {QStringLiteral(","), 0x2B}, {QStringLiteral("/"), 0x2C},
        {QStringLiteral("."), 0x2F}, {QStringLiteral("~"), 0x32},

        // Controls, navigation & modifiers
        {QStringLiteral("ENTER"), 0x24}, {QStringLiteral("TAB"), 0x30}, {QStringLiteral("SPACE"), 0x31},
        {QStringLiteral("BACKSPACE"), 0x33}, {QStringLiteral("ESC"), 0x35},
        {QStringLiteral("CMD"), 0x37}, {QStringLiteral("SHIFT"), 0x38}, {QStringLiteral("CAPSLOCK"), 0x39},
        {QStringLiteral("ALT"), 0x3A}, {QStringLiteral("CTRL"), 0x3B},
        {QStringLiteral("HOME"), 0x73}, {QStringLiteral("PGUP"), 0x74}, {QStringLiteral("DELETE"), 0x75},
        {QStringLiteral("END"), 0x77}, {QStringLiteral("PGDN"), 0x79},
        {QStringLiteral("LEFT"), 0x7B}, {QStringLiteral("RIGHT"), 0x7C},
        {QStringLiteral("DOWN"), 0x7D}, {QStringLiteral("UP"), 0x7E},

        // Keypad / Numpad
        {QStringLiteral("NUM."), 0x41}, {QStringLiteral("NUM*"), 0x43}, {QStringLiteral("NUM+"), 0x45},
        {QStringLiteral("NUM/"), 0x4B}, {QStringLiteral("NUMENTER"), 0x4C}, {QStringLiteral("NUM-"), 0x4E},
        {QStringLiteral("NUM="), 0x51},
        {QStringLiteral("NUM0"), 0x52}, {QStringLiteral("NUM1"), 0x53}, {QStringLiteral("NUM2"), 0x54},
        {QStringLiteral("NUM3"), 0x55}, {QStringLiteral("NUM4"), 0x56}, {QStringLiteral("NUM5"), 0x57},
        {QStringLiteral("NUM6"), 0x58}, {QStringLiteral("NUM7"), 0x59}, {QStringLiteral("NUM8"), 0x5B},
        {QStringLiteral("NUM9"), 0x5C},

        // Function keys F1-F20
        {QStringLiteral("F1"), 0x7A}, {QStringLiteral("F2"), 0x78}, {QStringLiteral("F3"), 0x63},
        {QStringLiteral("F4"), 0x76}, {QStringLiteral("F5"), 0x60}, {QStringLiteral("F6"), 0x61},
        {QStringLiteral("F7"), 0x62}, {QStringLiteral("F8"), 0x64}, {QStringLiteral("F9"), 0x65},
        {QStringLiteral("F10"), 0x6D}, {QStringLiteral("F11"), 0x67}, {QStringLiteral("F12"), 0x6F},
        {QStringLiteral("F13"), 0x69}, {QStringLiteral("F14"), 0x6B}, {QStringLiteral("F15"), 0x71},
        {QStringLiteral("F16"), 0x6A}, {QStringLiteral("F17"), 0x40}, {QStringLiteral("F18"), 0x4F},
        {QStringLiteral("F19"), 0x50}, {QStringLiteral("F20"), 0x5A}
    };
    return kMap.value(token.trimmed().toUpper(), -1);
}

int macMouseButtonIndexFromToken(const QString &token)
{
    const QString k = token.trimmed().toUpper();
    if (k == QStringLiteral("LMB") || k == QStringLiteral("LEFT") || k == QStringLiteral("MB1")) return 0;
    if (k == QStringLiteral("RMB") || k == QStringLiteral("RIGHT") || k == QStringLiteral("MB2")) return 1;
    if (k == QStringLiteral("MMB") || k == QStringLiteral("MIDDLE") || k == QStringLiteral("MB3")) return 2;
    if (k.startsWith(QStringLiteral("MB"))) {
        bool ok = false;
        const int n = k.mid(2).toInt(&ok);
        if (ok && n >= 1 && n <= 32) {
            return n - 1;
        }
    }
    return -1;
}
#endif

// ---- KeyCaptureButton ----

KeyCaptureButton::KeyCaptureButton(Mode mode, bool allowWheel, QWidget *parent)
    : QPushButton(parent)
    , m_mode(mode)
    , m_allowWheel(allowWheel)
    , m_value(mode == HotkeyTokenMode ? QStringLiteral("NONE") : QStringLiteral("Key_F"))
{
    setFocusPolicy(Qt::StrongFocus);
    setMinimumHeight(28);
    setToolTip(QStringLiteral(
        "<b>Klik untuk Rekam Tombol Apa Saja</b><br/>"
        "Mendukung seluruh keyboard (A–Z, 0–9, F1–F24, simbol, navigasi, numpad, modifier) &amp; semua tombol mouse (LMB–MB24%1).<br/>"
        "Tekan <b>Esc</b> untuk batal, <b>Backspace</b> untuk kosongkan (NONE).")
        .arg(m_allowWheel ? QStringLiteral(" + Scroll Wheel") : QString()));
    connect(this, &QPushButton::clicked, this, [this]() {
        if (!m_capturing) {
            startCapture();
        }
    });
    refreshDisplay();
}

void KeyCaptureButton::setValue(const QString &val)
{
    m_value = val.trimmed();
    if (m_value.isEmpty() && m_mode == HotkeyTokenMode) {
        m_value = QStringLiteral("NONE");
    }
    refreshDisplay();
}

void KeyCaptureButton::startCapture()
{
    m_capturing = true;
    setProperty("btnRole", "primary");
    style()->unpolish(this);
    style()->polish(this);
    setText(trPlus(QStringLiteral("🎯 Tekan tombol..."), QStringLiteral("🎯 Press any key...")));
    grabKeyboard();
    grabMouse();
}

void KeyCaptureButton::finishCapture(const QString &val)
{
    if (!m_capturing) return;
    m_capturing = false;
    releaseKeyboard();
    releaseMouse();
    setProperty("btnRole", "");
    style()->unpolish(this);
    style()->polish(this);
    m_value = val;
    refreshDisplay();
    emit valueChanged(m_value);
}

void KeyCaptureButton::cancelCapture()
{
    if (!m_capturing) return;
    m_capturing = false;
    releaseKeyboard();
    releaseMouse();
    setProperty("btnRole", "");
    style()->unpolish(this);
    style()->polish(this);
    refreshDisplay();
}

void KeyCaptureButton::refreshDisplay()
{
    if (m_mode == HotkeyTokenMode) {
        const QString disp = m_value.isEmpty() ? QStringLiteral("NONE") : m_value.toUpper();
        setText(disp);
    } else {
        const QString shortLbl = shortLabelFromKeymapName(m_value);
        setText(QStringLiteral("%1 (%2)").arg(shortLbl, m_value));
    }
}

void KeyCaptureButton::keyPressEvent(QKeyEvent *event)
{
    if (!m_capturing) {
        QPushButton::keyPressEvent(event);
        return;
    }
    event->accept();
    if (event->isAutoRepeat()) return;

    if (event->key() == Qt::Key_Escape) {
        cancelCapture();
        return;
    }
    if (m_mode == HotkeyTokenMode && event->key() == Qt::Key_Backspace) {
        finishCapture(QStringLiteral("NONE"));
        return;
    }

    const QString result = (m_mode == HotkeyTokenMode)
        ? tokenFromQtKey(event->key(), event->modifiers())
        : keymapNameFromQtKey(event->key());
    if (!result.isEmpty()) {
        finishCapture(result);
    }
}

void KeyCaptureButton::mousePressEvent(QMouseEvent *event)
{
    if (!m_capturing) {
        QPushButton::mousePressEvent(event);
        return;
    }
    event->accept();

    // If user clicks outside the button with LeftButton, treat as cancel; otherwise bind ANY mouse button!
    if (event->button() == Qt::LeftButton && !rect().contains(event->pos())) {
        cancelCapture();
        return;
    }

    const QString result = (m_mode == HotkeyTokenMode)
        ? tokenFromMouseButton(event->button())
        : keymapNameFromMouseButton(event->button());
    if (!result.isEmpty()) {
        finishCapture(result);
    }
}

void KeyCaptureButton::wheelEvent(QWheelEvent *event)
{
    if (!m_capturing || !m_allowWheel) {
        QPushButton::wheelEvent(event);
        return;
    }
    event->accept();
    QPoint d = event->angleDelta();
    if (d.isNull()) d = event->pixelDelta();
    int dir = 0;
    if (std::abs(d.y()) >= std::abs(d.x())) {
        if (d.y() > 0) dir = 1;
        else if (d.y() < 0) dir = 2;
    } else {
        if (d.x() > 0) dir = 4;
        else if (d.x() < 0) dir = 3;
    }
    if (dir > 0) {
        const QString result = (m_mode == HotkeyTokenMode)
            ? tokenFromWheelDir(dir)
            : keymapNameFromWheelDir(dir);
        if (!result.isEmpty()) {
            finishCapture(result);
        }
    }
}

void KeyCaptureButton::focusOutEvent(QFocusEvent *event)
{
    if (m_capturing) {
        cancelCapture();
    }
    QPushButton::focusOutEvent(event);
}

} // namespace UniversalInput
