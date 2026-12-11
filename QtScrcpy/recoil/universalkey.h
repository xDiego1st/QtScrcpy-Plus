#ifndef UNIVERSALKEY_H
#define UNIVERSALKEY_H

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QWheelEvent>

namespace UniversalInput {

// Convert any Qt::Key (+ optional keypad modifier) into canonical short token (e.g. "F1", "A", "NUM1", "CAPSLOCK", "-", "CTRL")
QString tokenFromQtKey(int qtKey, Qt::KeyboardModifiers mods = Qt::NoModifier);

// Convert any Qt::Key into QtScrcpy keymap JSON key string (e.g. "Key_A", "Key_F1", "Key_Space")
QString keymapNameFromQtKey(int qtKey);

// Convert any Qt::MouseButton into canonical short token ("LMB", "RMB", "MMB", "MB4".."MB26")
QString tokenFromMouseButton(Qt::MouseButton btn);

// Convert any Qt::MouseButton into QtScrcpy keymap JSON name ("LeftButton", "XButton1", "ExtraButton3".."ExtraButton24")
QString keymapNameFromMouseButton(Qt::MouseButton btn);

// Convert scroll wheel direction (1=Up, 2=Down, 3=Left, 4=Right) into canonical token / keymap JSON name
QString tokenFromWheelDir(int dir);
QString keymapNameFromWheelDir(int dir);

// Convert canonical token -> Qt::MouseButton (Qt::NoButton if not a mouse button)
Qt::MouseButton mouseButtonFromToken(const QString &token);

// Convert canonical token -> Qt::Key (0 if not a keyboard key)
int qtKeyFromToken(const QString &token);

// Convert keymap JSON name ("Key_F", "XButton1", "WheelUp") -> human-friendly short display label ("F", "MB4", "WH▲")
QString shortLabelFromKeymapName(const QString &keymapName);

#ifdef Q_OS_MACOS
// Complete macOS Carbon virtual keycode table (0x00..0x7E) covering A-Z, 0-9, F1-F20, Numpad, Arrows, Symbols & Modifiers
int macKeycodeFromToken(const QString &token);

// Complete macOS CGMouseButton index (0=Left, 1=Right, 2=Middle, 3=MB4, 4=MB5, ..., up to 31)
int macMouseButtonIndexFromToken(const QString &token);
#endif

// Reusable 1-click "Press Any Key / Mouse / Wheel" interactive capture button
class KeyCaptureButton : public QPushButton
{
    Q_OBJECT
public:
    enum Mode {
        HotkeyTokenMode = 0, // Stores canonical tokens like "F1", "MB4", "A", "NONE" (for No-Recoil Studio)
        KeymapNameMode = 1   // Stores QtScrcpy JSON names like "Key_F", "XButton1", "WheelUp" (for Keymap Manager)
    };

    explicit KeyCaptureButton(Mode mode = HotkeyTokenMode, bool allowWheel = false, QWidget *parent = nullptr);

    void setValue(const QString &val);
    QString value() const { return m_value; }
    bool isCapturing() const { return m_capturing; }

signals:
    void valueChanged(const QString &newValue);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

private:
    void startCapture();
    void finishCapture(const QString &val);
    void cancelCapture();
    void refreshDisplay();

    Mode m_mode = HotkeyTokenMode;
    bool m_allowWheel = false;
    bool m_capturing = false;
    QString m_value;
};

} // namespace UniversalInput

#endif // UNIVERSALKEY_H
