#include "macosrecoilbackend.h"

#ifdef Q_OS_MACOS

#import <Cocoa/Cocoa.h>
#include <ApplicationServices/ApplicationServices.h>
#include <CoreGraphics/CoreGraphics.h>

#include <QAbstractSpinBox>
#include <QApplication>
#include <QDesktopServices>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QUrl>
#include <QWidget>
#include <cmath>
#include <cstdint>

#include "recoilengine.h"

namespace Recoil {

namespace {

int qtKeyFromMacKeyCode(unsigned short kc)
{
    switch (kc) {
    // Letters A-Z
    case 0x00: return Qt::Key_A;
    case 0x01: return Qt::Key_S;
    case 0x02: return Qt::Key_D;
    case 0x03: return Qt::Key_F;
    case 0x04: return Qt::Key_H;
    case 0x05: return Qt::Key_G;
    case 0x06: return Qt::Key_Z;
    case 0x07: return Qt::Key_X;
    case 0x08: return Qt::Key_C;
    case 0x09: return Qt::Key_V;
    case 0x0B: return Qt::Key_B;
    case 0x0C: return Qt::Key_Q;
    case 0x0D: return Qt::Key_W;
    case 0x0E: return Qt::Key_E;
    case 0x0F: return Qt::Key_R;
    case 0x10: return Qt::Key_Y;
    case 0x11: return Qt::Key_T;
    case 0x1F: return Qt::Key_O;
    case 0x20: return Qt::Key_U;
    case 0x22: return Qt::Key_I;
    case 0x23: return Qt::Key_P;
    case 0x25: return Qt::Key_L;
    case 0x26: return Qt::Key_J;
    case 0x28: return Qt::Key_K;
    case 0x2D: return Qt::Key_N;
    case 0x2E: return Qt::Key_M;

    // Top-row digits 0-9
    case 0x12: return Qt::Key_1;
    case 0x13: return Qt::Key_2;
    case 0x14: return Qt::Key_3;
    case 0x15: return Qt::Key_4;
    case 0x16: return Qt::Key_6;
    case 0x17: return Qt::Key_5;
    case 0x19: return Qt::Key_9;
    case 0x1A: return Qt::Key_7;
    case 0x1C: return Qt::Key_8;
    case 0x1D: return Qt::Key_0;

    // Punctuation & symbols
    case 0x18: return Qt::Key_Equal;
    case 0x1B: return Qt::Key_Minus;
    case 0x1E: return Qt::Key_BracketRight;
    case 0x21: return Qt::Key_BracketLeft;
    case 0x27: return Qt::Key_Apostrophe;
    case 0x29: return Qt::Key_Semicolon;
    case 0x2A: return Qt::Key_Backslash;
    case 0x2B: return Qt::Key_Comma;
    case 0x2C: return Qt::Key_Slash;
    case 0x2F: return Qt::Key_Period;
    case 0x32: return Qt::Key_QuoteLeft;

    // Controls & navigation
    case 0x24: return Qt::Key_Return;
    case 0x30: return Qt::Key_Tab;
    case 0x31: return Qt::Key_Space;
    case 0x33: return Qt::Key_Backspace;
    case 0x35: return Qt::Key_Escape;
    case 0x39: return Qt::Key_CapsLock;
    case 0x73: return Qt::Key_Home;
    case 0x74: return Qt::Key_PageUp;
    case 0x75: return Qt::Key_Delete;
    case 0x77: return Qt::Key_End;
    case 0x79: return Qt::Key_PageDown;
    case 0x7B: return Qt::Key_Left;
    case 0x7C: return Qt::Key_Right;
    case 0x7D: return Qt::Key_Down;
    case 0x7E: return Qt::Key_Up;

    // Keypad / Numpad
    case 0x41: return Qt::Key_Period;
    case 0x43: return Qt::Key_Asterisk;
    case 0x45: return Qt::Key_Plus;
    case 0x4B: return Qt::Key_Slash;
    case 0x4C: return Qt::Key_Enter;
    case 0x4E: return Qt::Key_Minus;
    case 0x51: return Qt::Key_Equal;
    case 0x52: return Qt::Key_0;
    case 0x53: return Qt::Key_1;
    case 0x54: return Qt::Key_2;
    case 0x55: return Qt::Key_3;
    case 0x56: return Qt::Key_4;
    case 0x57: return Qt::Key_5;
    case 0x58: return Qt::Key_6;
    case 0x59: return Qt::Key_7;
    case 0x5B: return Qt::Key_8;
    case 0x5C: return Qt::Key_9;

    // Function keys F1-F20
    case 0x7A: return Qt::Key_F1;
    case 0x78: return Qt::Key_F2;
    case 0x63: return Qt::Key_F3;
    case 0x76: return Qt::Key_F4;
    case 0x60: return Qt::Key_F5;
    case 0x61: return Qt::Key_F6;
    case 0x62: return Qt::Key_F7;
    case 0x64: return Qt::Key_F8;
    case 0x65: return Qt::Key_F9;
    case 0x6D: return Qt::Key_F10;
    case 0x67: return Qt::Key_F11;
    case 0x6F: return Qt::Key_F12;
    case 0x69: return Qt::Key_F13;
    case 0x6B: return Qt::Key_F14;
    case 0x71: return Qt::Key_F15;
    case 0x6A: return Qt::Key_F16;
    case 0x40: return Qt::Key_F17;
    case 0x4F: return Qt::Key_F18;
    case 0x50: return Qt::Key_F19;
    case 0x5A: return Qt::Key_F20;
    default: return 0;
    }
}

bool isKeypadMacKeyCode(unsigned short kc)
{
    switch (kc) {
    case 0x41: case 0x43: case 0x45: case 0x4B: case 0x4C: case 0x4E: case 0x51:
    case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: case 0x58:
    case 0x59: case 0x5B: case 0x5C:
        return true;
    default:
        return false;
    }
}

Qt::KeyboardModifiers qtModifiersFromNSFlags(NSEventModifierFlags flags, unsigned short kc)
{
    Qt::KeyboardModifiers mods = Qt::NoModifier;
    if (flags & NSEventModifierFlagShift) mods |= Qt::ShiftModifier;
    if (flags & NSEventModifierFlagOption) mods |= Qt::AltModifier;
    if (flags & NSEventModifierFlagCommand) mods |= Qt::ControlModifier;
    if (flags & NSEventModifierFlagControl) mods |= Qt::MetaModifier;
    if (isKeypadMacKeyCode(kc)) mods |= Qt::KeypadModifier;
    return mods;
}

Qt::MouseButton qtMouseButtonFromNSEvent(NSEvent *ev)
{
    const NSEventType t = [ev type];
    if (t == NSEventTypeLeftMouseDown || t == NSEventTypeLeftMouseUp) return Qt::LeftButton;
    if (t == NSEventTypeRightMouseDown || t == NSEventTypeRightMouseUp) return Qt::RightButton;
    if (t == NSEventTypeOtherMouseDown || t == NSEventTypeOtherMouseUp) {
        const NSInteger bn = [ev buttonNumber];
        if (bn == 2) return Qt::MiddleButton;
        if (bn == 3) return Qt::BackButton;
        if (bn == 4) return Qt::ForwardButton;
        if (bn == 5) return Qt::TaskButton;
        if (bn >= 6 && bn <= 26) {
            return static_cast<Qt::MouseButton>(1 << bn);
        }
    }
    return Qt::NoButton;
}

bool isTextEditingFocusWidget()
{
    QWidget *fw = QApplication::focusWidget();
    if (!fw) return false;
    return qobject_cast<QLineEdit *>(fw) != nullptr
        || qobject_cast<QAbstractSpinBox *>(fw) != nullptr
        || qobject_cast<QTextEdit *>(fw) != nullptr
        || qobject_cast<QPlainTextEdit *>(fw) != nullptr;
}

void dispatchNSEventToRecoilEngine(NSEvent *ev, bool isLocal)
{
    if (!ev) return;

    // Never interfere while a KeyCaptureButton is actively grabbing input to record a binding
    if (isLocal && (QWidget::keyboardGrabber() != nullptr || QWidget::mouseGrabber() != nullptr)) {
        return;
    }

    const NSEventType t = [ev type];
    switch (t) {
    case NSEventTypeLeftMouseDown:
    case NSEventTypeRightMouseDown:
    case NSEventTypeOtherMouseDown: {
        const Qt::MouseButton btn = qtMouseButtonFromNSEvent(ev);
        if (btn != Qt::NoButton) {
            RecoilEngine::instance().notifyMouseButton(btn, true);
        }
        break;
    }
    case NSEventTypeLeftMouseUp:
    case NSEventTypeRightMouseUp:
    case NSEventTypeOtherMouseUp: {
        const Qt::MouseButton btn = qtMouseButtonFromNSEvent(ev);
        if (btn != Qt::NoButton) {
            RecoilEngine::instance().notifyMouseButton(btn, false);
        }
        break;
    }
    case NSEventTypeKeyDown: {
        if ([ev isARepeat]) return;
        const unsigned short kc = [ev keyCode];
        const int qtKey = qtKeyFromMacKeyCode(kc);
        if (qtKey == 0) return;

        // When typing inside a text box or spinbox, allow function keys (F1-F20) but ignore normal keys
        const bool isFuncKey = (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F24);
        if (isLocal && !isFuncKey && isTextEditingFocusWidget()) {
            return;
        }
        const Qt::KeyboardModifiers mods = qtModifiersFromNSFlags([ev modifierFlags], kc);
        RecoilEngine::instance().handleKeyPress(qtKey, mods);
        break;
    }
    case NSEventTypeKeyUp: {
        const int qtKey = qtKeyFromMacKeyCode([ev keyCode]);
        if (qtKey != 0) {
            RecoilEngine::instance().handleKeyRelease(qtKey);
        }
        break;
    }
    case NSEventTypeFlagsChanged: {
        const NSEventModifierFlags flags = [ev modifierFlags];
        if (flags & NSEventModifierFlagShift) {
            RecoilEngine::instance().handleKeyPress(Qt::Key_Shift, Qt::ShiftModifier);
        } else {
            RecoilEngine::instance().handleKeyRelease(Qt::Key_Shift);
        }
        break;
    }
    default:
        break;
    }
}

int truncEps(double v)
{
    return static_cast<int>(std::trunc(v + (v >= 0.0 ? 1e-9 : -1e-9)));
}

void computeDesktopBounds(double &minX, double &minY, double &maxX, double &maxY)
{
    CGDirectDisplayID displays[16];
    uint32_t count = 0;
    if (CGGetActiveDisplayList(16, displays, &count) == kCGErrorSuccess && count > 0) {
        minX = 1e9;
        minY = 1e9;
        maxX = -1e9;
        maxY = -1e9;
        for (uint32_t i = 0; i < count; ++i) {
            const CGRect r = CGDisplayBounds(displays[i]);
            if (r.origin.x < minX) minX = r.origin.x;
            if (r.origin.y < minY) minY = r.origin.y;
            if (r.origin.x + r.size.width - 1.0 > maxX) maxX = r.origin.x + r.size.width - 1.0;
            if (r.origin.y + r.size.height - 1.0 > maxY) maxY = r.origin.y + r.size.height - 1.0;
        }
        return;
    }
    const CGRect mainR = CGDisplayBounds(CGMainDisplayID());
    minX = mainR.origin.x;
    minY = mainR.origin.y;
    maxX = mainR.origin.x + mainR.size.width - 1.0;
    maxY = mainR.origin.y + mainR.size.height - 1.0;
}

} // namespace

struct MacOSRecoilBackend::Impl {
    id localMonitor = nil;
    id globalMonitor = nil;
    CGEventSourceRef eventSource = nullptr;
    double accX = 0.0;
    double accY = 0.0;
    double deltaRemX = 0.0;
    double deltaRemY = 0.0;
    double subpixelQuantum = 0.5;
};

MacOSRecoilBackend &MacOSRecoilBackend::instance()
{
    static MacOSRecoilBackend inst;
    return inst;
}

MacOSRecoilBackend::MacOSRecoilBackend()
    : m_impl(new Impl)
{
    // Create dedicated HID event source with 0.0s suppression and PermitAllEvents
    // so synthetic LeftMouseDragged posts never suppress physical hardware mouse drags.
    CGEventSourceRef src = CGEventSourceCreate(kCGEventSourceStateHIDSystemState);
    if (!src) {
        src = CGEventSourceCreate(kCGEventSourceStateCombinedSessionState);
    }
    if (src) {
        CGEventSourceSetLocalEventsSuppressionInterval(src, 0.0);
        CGEventSourceSetLocalEventsFilterDuringSuppressionState(
            src,
            kCGEventFilterMaskPermitAllEvents,
            kCGEventSuppressionStateSuppressionInterval);
        CGEventSourceSetLocalEventsFilterDuringSuppressionState(
            src,
            kCGEventFilterMaskPermitAllEvents,
            kCGEventSuppressionStateRemoteMouseDrag);
        m_impl->eventSource = src;
    }

    NSScreen *mainScr = [NSScreen mainScreen];
    if (mainScr && [mainScr backingScaleFactor] >= 2.0) {
        m_impl->subpixelQuantum = 0.5;
    } else {
        m_impl->subpixelQuantum = 1.0;
    }
}

MacOSRecoilBackend::~MacOSRecoilBackend()
{
    shutdown();
    if (m_impl) {
        if (m_impl->eventSource) {
            CFRelease(m_impl->eventSource);
            m_impl->eventSource = nullptr;
        }
        delete m_impl;
        m_impl = nullptr;
    }
}

void MacOSRecoilBackend::installEventMonitors()
{
    if (!m_impl) return;

    const NSEventMask mask = NSEventMaskKeyDown
                           | NSEventMaskKeyUp
                           | NSEventMaskFlagsChanged
                           | NSEventMaskLeftMouseDown
                           | NSEventMaskLeftMouseUp
                           | NSEventMaskRightMouseDown
                           | NSEventMaskRightMouseUp
                           | NSEventMaskOtherMouseDown
                           | NSEventMaskOtherMouseUp;

    if (m_impl->localMonitor == nil) {
        m_impl->localMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:mask
            handler:^NSEvent *(NSEvent *ev) {
                dispatchNSEventToRecoilEngine(ev, true);
                return ev;
            }];
    }

    if (m_impl->globalMonitor == nil) {
        m_impl->globalMonitor = [NSEvent addGlobalMonitorForEventsMatchingMask:mask
            handler:^(NSEvent *ev) {
                dispatchNSEventToRecoilEngine(ev, false);
            }];
    }
}

void MacOSRecoilBackend::shutdown()
{
    if (!m_impl) return;
    if (m_impl->localMonitor != nil) {
        [NSEvent removeMonitor:m_impl->localMonitor];
        m_impl->localMonitor = nil;
    }
    if (m_impl->globalMonitor != nil) {
        [NSEvent removeMonitor:m_impl->globalMonitor];
        m_impl->globalMonitor = nil;
    }
    resetAccumulator();
}

bool MacOSRecoilBackend::isMouseButtonDown(int buttonIndex) const
{
    if (buttonIndex < 0 || buttonIndex >= 32) {
        return false;
    }
    // [NSEvent pressedMouseButtons] works system-wide on macOS without TCC Input Monitoring!
    const NSUInteger mask = [NSEvent pressedMouseButtons];
    if ((mask & (static_cast<NSUInteger>(1) << static_cast<unsigned int>(buttonIndex))) != 0) {
        return true;
    }
    if (CGEventSourceButtonState(kCGEventSourceStateHIDSystemState, static_cast<CGMouseButton>(buttonIndex))) {
        return true;
    }
    return CGEventSourceButtonState(kCGEventSourceStateCombinedSessionState, static_cast<CGMouseButton>(buttonIndex));
}

bool MacOSRecoilBackend::isShiftDown() const
{
    if (([NSEvent modifierFlags] & NSEventModifierFlagShift) != 0) {
        return true;
    }
    return CGEventSourceKeyState(kCGEventSourceStateHIDSystemState, 56)
        || CGEventSourceKeyState(kCGEventSourceStateHIDSystemState, 60)
        || CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, 56)
        || CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, 60);
}

bool MacOSRecoilBackend::canPostEvents() const
{
    return AXIsProcessTrusted() || CGPreflightPostEventAccess();
}

bool MacOSRecoilBackend::canListenGlobalKeys() const
{
    return AXIsProcessTrusted() || CGPreflightListenEventAccess();
}

void MacOSRecoilBackend::requestPermissions()
{
    CGRequestPostEventAccess();
    CGRequestListenEventAccess();
    QDesktopServices::openUrl(QUrl(QStringLiteral("x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility")));
}

void MacOSRecoilBackend::resetAccumulator()
{
    if (!m_impl) return;
    m_impl->accX = 0.0;
    m_impl->accY = 0.0;
    m_impl->deltaRemX = 0.0;
    m_impl->deltaRemY = 0.0;
}

bool MacOSRecoilBackend::moveCursorRelativeFloat(double dx, double dy, bool lmbDown)
{
    if (!m_impl || !canPostEvents()) {
        return false;
    }

    const double q = (m_impl->subpixelQuantum >= 0.25) ? m_impl->subpixelQuantum : 0.5;
    m_impl->accX = qBound(-12.0, m_impl->accX + dx, 12.0);
    m_impl->accY = qBound(-12.0, m_impl->accY + dy, 12.0);

    const int qx = truncEps(m_impl->accX / q);
    const int qy = truncEps(m_impl->accY / q);
    if (qx == 0 && qy == 0) {
        return false;
    }

    const double stepX = static_cast<double>(qx) * q;
    const double stepY = static_cast<double>(qy) * q;
    m_impl->accX -= stepX;
    m_impl->accY -= stepY;

    m_impl->deltaRemX += stepX;
    m_impl->deltaRemY += stepY;
    const int intDx = truncEps(m_impl->deltaRemX);
    const int intDy = truncEps(m_impl->deltaRemY);
    m_impl->deltaRemX -= static_cast<double>(intDx);
    m_impl->deltaRemY -= static_cast<double>(intDy);

    CGEventRef locEv = CGEventCreate(nullptr);
    if (!locEv) {
        return false;
    }
    const CGPoint cur = CGEventGetLocation(locEv);
    CFRelease(locEv);

    double minX = 0.0, minY = 0.0, maxX = 1920.0, maxY = 1080.0;
    computeDesktopBounds(minX, minY, maxX, maxY);

    const CGPoint target = CGPointMake(
        qBound(minX, cur.x + stepX, maxX),
        qBound(minY, cur.y + stepY, maxY));

    const CGEventType evType = lmbDown ? kCGEventLeftMouseDragged : kCGEventMouseMoved;
    CGEventRef ev = CGEventCreateMouseEvent(m_impl->eventSource, evType, target, kCGMouseButtonLeft);
    if (!ev) {
        return false;
    }

    CGEventSetIntegerValueField(ev, kCGMouseEventDeltaX, static_cast<int64_t>(intDx));
    CGEventSetIntegerValueField(ev, kCGMouseEventDeltaY, static_cast<int64_t>(intDy));
    CGEventSetIntegerValueField(ev, kCGEventSourceUserData, static_cast<int64_t>(0x4E525433));
    CGEventPost(kCGHIDEventTap, ev);
    CFRelease(ev);
    return true;
}

} // namespace Recoil

#endif // Q_OS_MACOS
