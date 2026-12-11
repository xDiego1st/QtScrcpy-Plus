#include "macosrecoilbackend.h"

#ifdef Q_OS_MACOS

#import <Cocoa/Cocoa.h>
#include <ApplicationServices/ApplicationServices.h>
#include <CoreGraphics/CoreGraphics.h>
#include <pthread/qos.h>
#include <unistd.h>

#include <QAbstractSpinBox>
#include <QApplication>
#include <QDesktopServices>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QUrl>
#include <QWidget>

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

#include "recoilengine.h"

namespace Recoil {

namespace {

constexpr int64_t kMagicUserData = 0x4E525433LL; // "NRT3" tag for our synthetic events
constexpr CGEventField kFieldUnaccelX = static_cast<CGEventField>(170);
constexpr CGEventField kFieldUnaccelY = static_cast<CGEventField>(171);

double monotonicSec()
{
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

int truncEps(double v)
{
    return static_cast<int>(std::trunc(v + (v >= 0.0 ? 1e-9 : -1e-9)));
}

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

        // When typing inside a text box or spinbox, allow function keys (F1-F24) but ignore normal keys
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

struct DesktopBounds {
    double minX = 0.0;
    double minY = 0.0;
    double maxX = 1920.0;
    double maxY = 1080.0;
};

DesktopBounds queryDesktopBounds()
{
    DesktopBounds b;
    CGDirectDisplayID displays[16];
    uint32_t count = 0;
    if (CGGetActiveDisplayList(16, displays, &count) == kCGErrorSuccess && count > 0) {
        b.minX = 1e9;
        b.minY = 1e9;
        b.maxX = -1e9;
        b.maxY = -1e9;
        for (uint32_t i = 0; i < count; ++i) {
            const CGRect r = CGDisplayBounds(displays[i]);
            if (r.origin.x < b.minX) b.minX = r.origin.x;
            if (r.origin.y < b.minY) b.minY = r.origin.y;
            if (r.origin.x + r.size.width - 1.0 > b.maxX) b.maxX = r.origin.x + r.size.width - 1.0;
            if (r.origin.y + r.size.height - 1.0 > b.maxY) b.maxY = r.origin.y + r.size.height - 1.0;
        }
        return b;
    }
    const CGRect mainR = CGDisplayBounds(CGMainDisplayID());
    b.minX = mainR.origin.x;
    b.minY = mainR.origin.y;
    b.maxX = mainR.origin.x + mainR.size.width - 1.0;
    b.maxY = mainR.origin.y + mainR.size.height - 1.0;
    return b;
}

bool queryCursorLocation(CGPoint &outPt)
{
    CGEventRef ev = CGEventCreate(nullptr);
    if (!ev) {
        return false;
    }
    outPt = CGEventGetLocation(ev);
    CFRelease(ev);
    return true;
}

struct FusedHwStep {
    bool valid = false;
    double nx = 0.0;
    double ny = 0.0;
    int outDx = 0;
    int outDy = 0;
    int ix = 0;
    int iy = 0;
    bool deltaOnly = false;
};

struct TimerStep {
    bool valid = false;
    double nx = 0.0;
    double ny = 0.0;
    int intDx = 0;
    int intDy = 0;
    bool deltaOnly = false;
};

class CursorFusionState
{
public:
    static constexpr double kHwYieldWindowSec = 0.020;

    void setFiring(bool firing, bool hasAnchor, CGPoint anchorPos)
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        if (firing) {
            const bool wasActive = m_active;
            m_active = true;
            if (!wasActive) {
                m_pendingRx = 0.0;
                m_pendingRy = 0.0;
                m_deltaRemX = 0.0;
                m_deltaRemY = 0.0;
                m_disassociatedStreak = 0;
                if (hasAnchor) {
                    m_curX = anchorPos.x;
                    m_curY = anchorPos.y;
                    m_lastHwRawX = m_curX;
                    m_lastHwRawY = m_curY;
                    m_hasLastHwRaw = true;
                    m_anchored = true;
                } else {
                    m_anchored = false;
                    m_hasLastHwRaw = false;
                }
            }
        } else {
            m_active = false;
            m_anchored = false;
            m_hasLastHwRaw = false;
            m_disassociatedStreak = 0;
            m_pendingRx = 0.0;
            m_pendingRy = 0.0;
            m_deltaRemX = 0.0;
            m_deltaRemY = 0.0;
        }
    }

    void onIdleHwMove(double hwX, double hwY, double nowSec)
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        m_curX = hwX;
        m_curY = hwY;
        m_lastHwRawX = hwX;
        m_lastHwRawY = hwY;
        m_hasLastHwRaw = true;
        m_anchored = false;
        m_lastHwTs = nowSec;
    }

    FusedHwStep fuseHardwareEvent(double hwX, double hwY, int hwDx, int hwDy,
                                  const DesktopBounds &bounds, bool forceDeltaOnly,
                                  double nowSec)
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        FusedHwStep out;

        if (m_hasLastHwRaw && (std::abs(hwDx) + std::abs(hwDy)) >= 2) {
            if (std::fabs(hwX - m_lastHwRawX) < 0.01 && std::fabs(hwY - m_lastHwRawY) < 0.01) {
                m_disassociatedStreak = qMin(10, m_disassociatedStreak + 1);
            } else {
                m_disassociatedStreak = 0;
            }
        }

        m_lastHwRawX = hwX;
        m_lastHwRawY = hwY;
        m_hasLastHwRaw = true;
        m_lastHwTs = nowSec;
        m_anchored = false;

        const int ix = qBound(-6, truncEps(m_pendingRx), 6);
        const int iy = qBound(-6, truncEps(m_pendingRy), 6);
        if (ix == 0 && iy == 0) {
            return out;
        }

        m_pendingRx -= static_cast<double>(ix);
        m_pendingRy -= static_cast<double>(iy);

        out.valid = true;
        out.ix = ix;
        out.iy = iy;
        out.outDx = hwDx + ix;
        out.outDy = hwDy + iy;
        out.deltaOnly = forceDeltaOnly || (m_disassociatedStreak >= 2);
        if (out.deltaOnly) {
            out.nx = hwX;
            out.ny = hwY;
            return out;
        }

        out.nx = qBound(bounds.minX, hwX + static_cast<double>(ix), bounds.maxX);
        out.ny = qBound(bounds.minY, hwY + static_cast<double>(iy), bounds.maxY);
        m_lastHwRawX = out.nx;
        m_lastHwRawY = out.ny;
        return out;
    }

    TimerStep queueOrStepTimer(double rx, double ry, double quantum,
                               bool hasOsPos, CGPoint osPos,
                               const DesktopBounds &bounds, bool forceDeltaOnly,
                               bool tapRunning, double nowSec)
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        TimerStep out;

        m_pendingRx = qBound(-32.0, m_pendingRx + rx, 32.0);
        m_pendingRy = qBound(-32.0, m_pendingRy + ry, 32.0);

        // Single-writer yield rule: let the active hardware CGEventTap apply queued macro deltas
        if (tapRunning && (nowSec - m_lastHwTs) < kHwYieldWindowSec) {
            return out;
        }

        const double q = (quantum >= 0.25) ? quantum : 0.5;
        const int qx = truncEps(m_pendingRx / q);
        const int qy = truncEps(m_pendingRy / q);
        if (qx == 0 && qy == 0) {
            return out;
        }

        const double stepX = static_cast<double>(qx) * q;
        const double stepY = static_cast<double>(qy) * q;
        m_pendingRx -= stepX;
        m_pendingRy -= stepY;

        m_deltaRemX += stepX;
        m_deltaRemY += stepY;
        const int intDx = truncEps(m_deltaRemX);
        const int intDy = truncEps(m_deltaRemY);
        m_deltaRemX -= static_cast<double>(intDx);
        m_deltaRemY -= static_cast<double>(intDy);

        if (forceDeltaOnly) {
            if (intDx == 0 && intDy == 0) {
                return out;
            }
            out.valid = true;
            out.nx = hasOsPos ? osPos.x : m_lastHwRawX;
            out.ny = hasOsPos ? osPos.y : m_lastHwRawY;
            out.intDx = intDx;
            out.intDy = intDy;
            out.deltaOnly = true;
            return out;
        }

        if (!m_anchored) {
            if (hasOsPos) {
                m_curX = osPos.x;
                m_curY = osPos.y;
            } else if (m_hasLastHwRaw) {
                m_curX = m_lastHwRawX;
                m_curY = m_lastHwRawY;
            }
            m_anchored = true;
        } else if (hasOsPos) {
            if (!tapRunning) {
                if (std::fabs(osPos.x - m_curX) > 2.5 || std::fabs(osPos.y - m_curY) > 2.5) {
                    m_curX = osPos.x;
                    m_curY = osPos.y;
                    return out;
                }
            } else {
                if (std::fabs(osPos.x - m_curX) > 1.5 || std::fabs(osPos.y - m_curY) > 1.5) {
                    m_curX = osPos.x;
                    m_curY = osPos.y;
                }
            }
        }

        m_curX = qBound(bounds.minX, m_curX + stepX, bounds.maxX);
        m_curY = qBound(bounds.minY, m_curY + stepY, bounds.maxY);

        out.valid = true;
        out.nx = m_curX;
        out.ny = m_curY;
        out.intDx = intDx;
        out.intDy = intDy;
        out.deltaOnly = false;
        return out;
    }

private:
    std::mutex m_mtx;
    bool m_active = false;
    bool m_anchored = false;
    double m_curX = 0.0;
    double m_curY = 0.0;
    double m_pendingRx = 0.0;
    double m_pendingRy = 0.0;
    double m_deltaRemX = 0.0;
    double m_deltaRemY = 0.0;
    double m_lastHwTs = 0.0;
    double m_lastHwRawX = 0.0;
    double m_lastHwRawY = 0.0;
    bool m_hasLastHwRaw = false;
    int m_disassociatedStreak = 0;
};

} // namespace

struct MacOSRecoilBackend::Impl {
    id localMonitor = nil;
    id globalMonitor = nil;
    CGEventSourceRef eventSource = nullptr;
    double subpixelQuantum = 0.5;

    CursorFusionState fusion;
    std::atomic<bool> firingActive{false};
    std::atomic<bool> directTouchBypass{false};
    std::atomic<bool> deltaOnlyLock{false};
    std::atomic<bool> tapRunning{false};
    std::atomic<bool> closed{false};

    std::mutex boundsMutex;
    DesktopBounds cachedBounds;
    double boundsUpdatedSec = 0.0;

    std::mutex tapMutex;
    CFMachPortRef tapPort = nullptr;
    CFRunLoopRef tapRunLoop = nullptr;
    std::thread tapThread;
    std::condition_variable tapReadyCv;
    bool tapReadySignaled = false;

    DesktopBounds getBounds(bool forceRefresh = false)
    {
        std::lock_guard<std::mutex> lk(boundsMutex);
        const double now = monotonicSec();
        if (forceRefresh || boundsUpdatedSec <= 0.0 || (now - boundsUpdatedSec) >= 5.0) {
            cachedBounds = queryDesktopBounds();
            boundsUpdatedSec = now;
        }
        return cachedBounds;
    }

    static CGEventRef tapCallback(CGEventTapProxy /*proxy*/, CGEventType type,
                                  CGEventRef event, void *userInfo)
    {
        auto *self = static_cast<Impl *>(userInfo);
        if (!self) {
            return event;
        }

        if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
            if (self->tapPort && !self->closed.load(std::memory_order_relaxed)) {
                CGEventTapEnable(self->tapPort, true);
            }
            return event;
        }

        if (!event) {
            return event;
        }
        if (type != kCGEventMouseMoved
            && type != kCGEventLeftMouseDragged
            && type != kCGEventRightMouseDragged
            && type != kCGEventOtherMouseDragged) {
            return event;
        }

        // Instant <1us passthrough when Direct Touch (~) is active or event is our synthetic packet
        if (self->directTouchBypass.load(std::memory_order_relaxed)) {
            return event;
        }
        if (CGEventGetIntegerValueField(event, kCGEventSourceUserData) == kMagicUserData) {
            return event;
        }

        const CGPoint hwLoc = CGEventGetLocation(event);
        const double nowSec = monotonicSec();

        if (!self->firingActive.load(std::memory_order_relaxed)) {
            self->fusion.onIdleHwMove(hwLoc.x, hwLoc.y, nowSec);
            return event;
        }

        const int hwDx = static_cast<int>(CGEventGetIntegerValueField(event, kCGMouseEventDeltaX));
        const int hwDy = static_cast<int>(CGEventGetIntegerValueField(event, kCGMouseEventDeltaY));
        const DesktopBounds bounds = self->getBounds(false);
        const bool forceDelta = self->deltaOnlyLock.load(std::memory_order_relaxed);
        const FusedHwStep fused = self->fusion.fuseHardwareEvent(
            hwLoc.x, hwLoc.y, hwDx, hwDy, bounds, forceDelta, nowSec);

        if (!fused.valid) {
            return event;
        }

        const int64_t hwUdx = CGEventGetIntegerValueField(event, kFieldUnaccelX);
        const int64_t hwUdy = CGEventGetIntegerValueField(event, kFieldUnaccelY);
        const int64_t outUdx = hwUdx + static_cast<int64_t>(fused.ix);
        const int64_t outUdy = hwUdy + static_cast<int64_t>(fused.iy);

        if (fused.deltaOnly) {
            CGEventSetIntegerValueField(event, kCGMouseEventDeltaX, static_cast<int64_t>(fused.outDx));
            CGEventSetIntegerValueField(event, kCGMouseEventDeltaY, static_cast<int64_t>(fused.outDy));
            CGEventSetIntegerValueField(event, kFieldUnaccelX, outUdx);
            CGEventSetIntegerValueField(event, kFieldUnaccelY, outUdy);
            return event;
        }

        const CGMouseButton btn = static_cast<CGMouseButton>(
            CGEventGetIntegerValueField(event, kCGMouseEventButtonNumber));
        const CGEventFlags flags = CGEventGetFlags(event);
        const int64_t evNum = CGEventGetIntegerValueField(event, kCGMouseEventNumber);
        const int64_t clickState = CGEventGetIntegerValueField(event, kCGMouseEventClickState);
        const CGPoint target = CGPointMake(fused.nx, fused.ny);

        CGWarpMouseCursorPosition(target);
        CGAssociateMouseAndMouseCursorPosition(true);

        CGEventRef synth = CGEventCreateMouseEvent(self->eventSource, type, target, btn);
        if (!synth) {
            return event;
        }

        CGEventSetFlags(synth, flags);
        CGEventSetIntegerValueField(synth, kCGMouseEventNumber, evNum);
        CGEventSetIntegerValueField(synth, kCGMouseEventClickState, clickState);
        CGEventSetIntegerValueField(synth, kCGMouseEventDeltaX, static_cast<int64_t>(fused.outDx));
        CGEventSetIntegerValueField(synth, kCGMouseEventDeltaY, static_cast<int64_t>(fused.outDy));
        CGEventSetIntegerValueField(synth, kFieldUnaccelX, outUdx);
        CGEventSetIntegerValueField(synth, kFieldUnaccelY, outUdy);
        CGEventSetIntegerValueField(synth, kCGEventSourceUserData, kMagicUserData);
        CGEventPost(kCGHIDEventTap, synth);
        CFRelease(synth);
        return nullptr;
    }

    void runTapLoop()
    {
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);

        CFRunLoopSourceRef source = nullptr;
        {
            std::lock_guard<std::mutex> lk(tapMutex);
            if (!tapPort || closed.load(std::memory_order_relaxed)) {
                tapReadySignaled = true;
                tapReadyCv.notify_all();
                return;
            }
            source = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, tapPort, 0);
            if (!source) {
                tapReadySignaled = true;
                tapReadyCv.notify_all();
                return;
            }
            tapRunLoop = CFRunLoopGetCurrent();
            CFRunLoopAddSource(tapRunLoop, source, kCFRunLoopCommonModes);
            CGEventTapEnable(tapPort, true);
            tapRunning.store(true, std::memory_order_release);
            tapReadySignaled = true;
            tapReadyCv.notify_all();
        }

        CFRunLoopRun();

        {
            std::lock_guard<std::mutex> lk(tapMutex);
            tapRunning.store(false, std::memory_order_release);
            tapRunLoop = nullptr;
        }
        if (source) {
            CFRelease(source);
        }
    }

    void stopEventTap()
    {
        std::thread toJoin;
        {
            std::lock_guard<std::mutex> lk(tapMutex);
            if (tapPort) {
                CGEventTapEnable(tapPort, false);
                CFMachPortInvalidate(tapPort);
            }
            if (tapRunLoop) {
                CFRunLoopStop(tapRunLoop);
            }
            if (tapThread.joinable()) {
                toJoin = std::move(tapThread);
            }
        }
        if (toJoin.joinable()) {
            toJoin.join();
        }
        {
            std::lock_guard<std::mutex> lk(tapMutex);
            if (tapPort) {
                CFRelease(tapPort);
                tapPort = nullptr;
            }
            tapRunning.store(false, std::memory_order_release);
            tapReadySignaled = false;
        }
    }
};

MacOSRecoilBackend &MacOSRecoilBackend::instance()
{
    static MacOSRecoilBackend inst;
    return inst;
}

MacOSRecoilBackend::MacOSRecoilBackend()
    : m_impl(new Impl)
{
    // Dedicated HID event source with 0.0s suppression & PermitAllEvents so synthetic drags
    // never mute physical mouse input.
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
    if (mainScr && [mainScr backingScaleFactor] >= 1.75) {
        m_impl->subpixelQuantum = 0.5;
    } else {
        m_impl->subpixelQuantum = 1.0;
    }
    m_impl->getBounds(true);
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
    m_impl->closed.store(false, std::memory_order_release);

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

    ensureEventTap();
}

void MacOSRecoilBackend::shutdown()
{
    if (!m_impl) return;
    m_impl->closed.store(true, std::memory_order_release);
    m_impl->firingActive.store(false, std::memory_order_release);
    m_impl->stopEventTap();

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
    // [NSEvent pressedMouseButtons] works system-wide on macOS without TCC Input Monitoring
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

bool MacOSRecoilBackend::isAccessibilityTrusted() const
{
    return AXIsProcessTrusted();
}

bool MacOSRecoilBackend::canPostEvents() const
{
    return AXIsProcessTrusted() || CGPreflightPostEventAccess();
}

bool MacOSRecoilBackend::canListenGlobalKeys() const
{
    return AXIsProcessTrusted() || CGPreflightListenEventAccess();
}

bool MacOSRecoilBackend::isEventTapActive() const
{
    return m_impl && m_impl->tapRunning.load(std::memory_order_acquire);
}

void MacOSRecoilBackend::requestPermissions()
{
    NSDictionary *opts = @{(__bridge NSString *)kAXTrustedCheckOptionPrompt: @YES};
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)opts);
    CGRequestPostEventAccess();
    CGRequestListenEventAccess();
    QDesktopServices::openUrl(QUrl(QStringLiteral("x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility")));
    ensureEventTap();
}

bool MacOSRecoilBackend::ensureEventTap()
{
    if (!m_impl || m_impl->closed.load(std::memory_order_acquire)) {
        return false;
    }
    if (m_impl->tapRunning.load(std::memory_order_acquire)) {
        return true;
    }
    // Safety gate: only create an intercepting tap when Accessibility is live-trusted
    if (!AXIsProcessTrusted()) {
        return false;
    }

    std::unique_lock<std::mutex> lk(m_impl->tapMutex);
    if (m_impl->tapRunning.load(std::memory_order_acquire)) {
        return true;
    }
    if (m_impl->tapThread.joinable()) {
        lk.unlock();
        m_impl->stopEventTap();
        lk.lock();
    }

    const CGEventMask mask = (CGEventMaskBit(kCGEventMouseMoved)
                            | CGEventMaskBit(kCGEventLeftMouseDragged)
                            | CGEventMaskBit(kCGEventRightMouseDragged)
                            | CGEventMaskBit(kCGEventOtherMouseDragged));

    CFMachPortRef port = CGEventTapCreate(
        kCGHIDEventTap,
        kCGHeadInsertEventTap,
        kCGEventTapOptionDefault,
        mask,
        &Impl::tapCallback,
        m_impl);
    if (!port) {
        port = CGEventTapCreate(
            kCGSessionEventTap,
            kCGHeadInsertEventTap,
            kCGEventTapOptionDefault,
            mask,
            &Impl::tapCallback,
            m_impl);
    }
    if (!port) {
        return false;
    }

    m_impl->tapPort = port;
    m_impl->tapReadySignaled = false;
    Impl *implPtr = m_impl;
    m_impl->tapThread = std::thread([implPtr]() { implPtr->runTapLoop(); });

    m_impl->tapReadyCv.wait_for(lk, std::chrono::milliseconds(350), [implPtr]() {
        return implPtr->tapReadySignaled;
    });
    return m_impl->tapRunning.load(std::memory_order_acquire);
}

void MacOSRecoilBackend::setFiringState(bool active)
{
    if (!m_impl) return;

    if (active) {
        if (!m_impl->tapRunning.load(std::memory_order_acquire) && AXIsProcessTrusted()) {
            ensureEventTap();
        }
        m_impl->getBounds(true);
        CGPoint anchor = CGPointZero;
        const bool hasAnchor = queryCursorLocation(anchor);
        m_impl->fusion.setFiring(true, hasAnchor, anchor);
        m_impl->firingActive.store(true, std::memory_order_release);
    } else {
        m_impl->firingActive.store(false, std::memory_order_release);
        m_impl->fusion.setFiring(false, false, CGPointZero);
    }
}

void MacOSRecoilBackend::setDirectTouchBypass(bool bypass)
{
    if (!m_impl) return;
    m_impl->directTouchBypass.store(bypass, std::memory_order_release);
}

void MacOSRecoilBackend::resetAccumulator()
{
    if (!m_impl) return;
    m_impl->firingActive.store(false, std::memory_order_release);
    m_impl->fusion.setFiring(false, false, CGPointZero);
}

bool MacOSRecoilBackend::queueRecoil(double dx, double dy, bool lmbDown, bool rmbDown, bool deltaOnlyLock)
{
    if (!m_impl || m_impl->closed.load(std::memory_order_acquire)) {
        return false;
    }

    m_impl->deltaOnlyLock.store(deltaOnlyLock, std::memory_order_relaxed);
    const bool tapRunning = m_impl->tapRunning.load(std::memory_order_acquire);
    const DesktopBounds bounds = m_impl->getBounds(false);

    CGPoint osPos = CGPointZero;
    const bool hasOsPos = queryCursorLocation(osPos);

    const TimerStep step = m_impl->fusion.queueOrStepTimer(
        dx, dy,
        m_impl->subpixelQuantum,
        hasOsPos, osPos,
        bounds,
        deltaOnlyLock,
        tapRunning,
        monotonicSec());

    if (!step.valid) {
        return false;
    }

    const CGPoint target = CGPointMake(step.nx, step.ny);
    if (!step.deltaOnly) {
        // Warp cursor + immediately re-associate to cancel macOS 0.25s post-warp suppression
        CGWarpMouseCursorPosition(target);
        CGAssociateMouseAndMouseCursorPosition(true);
    }

    CGEventType evType = kCGEventMouseMoved;
    CGMouseButton btn = kCGMouseButtonLeft;
    if (lmbDown) {
        evType = kCGEventLeftMouseDragged;
        btn = kCGMouseButtonLeft;
    } else if (rmbDown) {
        evType = kCGEventRightMouseDragged;
        btn = kCGMouseButtonRight;
    }

    CGEventRef ev = CGEventCreateMouseEvent(m_impl->eventSource, evType, target, btn);
    if (!ev) {
        return !step.deltaOnly;
    }

    CGEventSetIntegerValueField(ev, kCGMouseEventDeltaX, static_cast<int64_t>(step.intDx));
    CGEventSetIntegerValueField(ev, kCGMouseEventDeltaY, static_cast<int64_t>(step.intDy));
    CGEventSetIntegerValueField(ev, kFieldUnaccelX, static_cast<int64_t>(step.intDx));
    CGEventSetIntegerValueField(ev, kFieldUnaccelY, static_cast<int64_t>(step.intDy));
    CGEventSetIntegerValueField(ev, kCGEventSourceUserData, kMagicUserData);
    CGEventPost(kCGHIDEventTap, ev);
    CFRelease(ev);
    return true;
}

CursorTestResult MacOSRecoilBackend::testCursorMove(int dy)
{
    CursorTestResult res;
    if (!m_impl) {
        res.message = QStringLiteral("Backend macOS Quartz tidak tersedia.");
        return res;
    }

    ensureEventTap();
    res.accessibilityTrusted = AXIsProcessTrusted();
    res.eventTapActive = isEventTapActive();

    CGPoint before = CGPointZero;
    if (!queryCursorLocation(before)) {
        res.message = QStringLiteral("Gagal membaca posisi kursor macOS.");
        return res;
    }

    const bool prevBypass = m_impl->directTouchBypass.load(std::memory_order_acquire);
    m_impl->directTouchBypass.store(false, std::memory_order_release);
    setFiringState(true);
    queueRecoil(0.0, static_cast<double>(dy), false, false, false);
    usleep(45000);
    setFiringState(false);
    m_impl->directTouchBypass.store(prevBypass, std::memory_order_release);

    CGPoint after = CGPointZero;
    queryCursorLocation(after);
    res.actualDx = after.x - before.x;
    res.actualDy = after.y - before.y;
    res.moved = (std::fabs(res.actualDy) >= 1.0 || std::fabs(res.actualDx) >= 1.0);

    if (res.moved) {
        res.message = QStringLiteral("Test Kursor OK! Kursor bergerak (%1, %2 px) • %3")
            .arg(res.actualDx, 0, 'f', 1)
            .arg(res.actualDy, 0, 'f', 1)
            .arg(res.eventTapActive
                     ? QStringLiteral("CGEventTap Fusion Aktif")
                     : QStringLiteral("Quartz Warp Aktif (toggle Accessibility OFF→ON untuk EventTap Fusion)"));
    } else {
        res.message = QStringLiteral(
            "Kursor tidak bergerak (diblokir macOS TCC untuk build baru ini). "
            "Buka System Settings → Privacy & Security → Accessibility, hapus (-) lalu tambahkan (+) ulang / "
            "toggle OFF→ON 'QtScrcpyPlus', lalu klik Test Kursor kembali.");
    }
    return res;
}

} // namespace Recoil

#endif // Q_OS_MACOS
