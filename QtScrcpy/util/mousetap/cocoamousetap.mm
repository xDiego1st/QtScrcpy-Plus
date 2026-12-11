#import <Cocoa/Cocoa.h>
#include <CoreGraphics/CoreGraphics.h>
#include <pthread/qos.h>
#include <cmath>
#include <cstdint>
#include <QDebug>

#include "cocoamousetap.h"

struct MouseEventTapData {
    id localMonitor = nil;
    NSTimer *repinTimer = nil;
    id<NSObject> latencyActivity = nil;
    bool relativeLocked = false;
    QRect lockedRect;
    CGPoint centerPt = CGPointZero;
    double lockTimestamp = 0.0;
    std::function<void(double, double)> deltaCallback;
};

static inline void repinCursorIfDrifted(MouseEventTapData *data, CGPoint loc, double tolerance)
{
    if (!data || !data->relativeLocked) {
        return;
    }
    if (std::fabs(loc.x - data->centerPt.x) > tolerance || std::fabs(loc.y - data->centerPt.y) > tolerance) {
        CGAssociateMouseAndMouseCursorPosition(false);
        CGWarpMouseCursorPosition(data->centerPt);
        int32_t d1 = 0, d2 = 0;
        CGGetLastMouseDelta(&d1, &d2);
    }
}

static inline bool isGameplayCmdShieldKey(unsigned short kc)
{
    // Shield all standard gameplay keys (A-Z, 0-9, punctuation, space, tab, arrows, F1-F12)
    // from macOS Cmd+Key shortcuts (Cmd+H Hide, Cmd+M Minimize, Cmd+W Close, etc.)
    // while keeping Cmd+Q (12) only when user explicitly isn't in FPS lock or keeping all safe:
    // Actually allow Cmd+Q (12)? Wait: Q is Lean-Left in PUBG/FPS! Shield Q too so Cmd+Q never quits mid-fight.
    if (kc <= 53) { // All ANSI letters, numbers, symbols, Space(49), Backtick(50), Delete(51), Esc(53)
        return true;
    }
    if (kc >= 65 && kc <= 92) { // Keypad 0-9 & operators
        return true;
    }
    if (kc >= 96 && kc <= 126) { // F1-F12, Home/End/PageUp/PageDown, Arrow keys
        return true;
    }
    return false;
}

CocoaMouseTap::CocoaMouseTap(QObject *parent)
    : QObject(parent)
{
    m_tapData = new MouseEventTapData;
}

CocoaMouseTap::~CocoaMouseTap()
{
    quitMouseEventTap();
    if (m_tapData) {
        delete m_tapData;
        m_tapData = Q_NULLPTR;
    }
}

void CocoaMouseTap::initMouseEventTap()
{
    // Elevate main input thread to interactive QoS for minimum input dispatch latency.
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
}

void CocoaMouseTap::setRelativeDeltaCallback(std::function<void(double, double)> cb)
{
    if (m_tapData) {
        m_tapData->deltaCallback = std::move(cb);
    }
}

void CocoaMouseTap::enableMouseEventTap(QRect rc, bool enabled)
{
    if (!m_tapData) {
        return;
    }

    if (enabled && !rc.isEmpty()) {
        const CGPoint newCenter = CGPointMake(rc.center().x(), rc.center().y());
        m_tapData->centerPt = newCenter;

        if (m_tapData->relativeLocked && m_tapData->lockedRect == rc && m_tapData->localMonitor != nil) {
            return;
        }

        if (m_tapData->latencyActivity == nil) {
            id<NSObject> act = [[NSProcessInfo processInfo]
                beginActivityWithOptions:(NSActivityUserInitiated | NSActivityLatencyCritical)
                                  reason:@"QtScrcpy Realtime Zero-Latency Input"];
#if !__has_feature(objc_arc)
            [act retain];
#endif
            m_tapData->latencyActivity = act;
        }

        // True macOS FPS relative mouse lock:
        // 1) Dissociate mouse from cursor first so warp does not generate synthetic drift
        // 2) Disable AppKit 60Hz mouse coalescing for raw un-coalesced HID deltas
        // 3) Park cursor dead-center inside mirror window so clicks never escape to desktop/Dock
        // 4) Drain any pre-lock accumulated hardware delta
        CGAssociateMouseAndMouseCursorPosition(false);
        [NSEvent setMouseCoalescingEnabled:NO];
        CGWarpMouseCursorPosition(newCenter);
        int32_t discardDx = 0;
        int32_t discardDy = 0;
        CGGetLastMouseDelta(&discardDx, &discardDy);

        m_tapData->relativeLocked = true;
        m_tapData->lockedRect = rc;
        m_tapData->lockTimestamp = CFAbsoluteTimeGetCurrent();

        if (m_tapData->localMonitor == nil) {
            NSEventMask mask = NSEventMaskMouseMoved
                             | NSEventMaskLeftMouseDragged
                             | NSEventMaskRightMouseDragged
                             | NSEventMaskOtherMouseDragged
                             | NSEventMaskLeftMouseDown
                             | NSEventMaskRightMouseDown
                             | NSEventMaskOtherMouseDown
                             | NSEventMaskKeyDown
                             | NSEventMaskKeyUp;
            MouseEventTapData *data = m_tapData;
            m_tapData->localMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:mask
                handler:^NSEvent *(NSEvent *ev) {
                    if (!data || !data->relativeLocked) {
                        return ev;
                    }
                    const NSEventType evType = [ev type];
                    if (evType == NSEventTypeKeyDown || evType == NSEventTypeKeyUp) {
                        const NSEventModifierFlags flags = [ev modifierFlags];
                        if ((flags & NSEventModifierFlagCommand) && isGameplayCmdShieldKey([ev keyCode])) {
                            NSString *chars = [ev charactersIgnoringModifiers] ?: @"";
                            NSEvent *cleanEv = [NSEvent keyEventWithType:evType
                                                                location:[ev locationInWindow]
                                                           modifierFlags:(flags & ~NSEventModifierFlagCommand)
                                                               timestamp:[ev timestamp]
                                                            windowNumber:[ev windowNumber]
                                                                 context:nil
                                                              characters:chars
                                             charactersIgnoringModifiers:chars
                                                               isARepeat:[ev isARepeat]
                                                                 keyCode:[ev keyCode]];
                            return cleanEv ?: ev;
                        }
                        return ev;
                    }

                    if (evType == NSEventTypeMouseMoved
                        || evType == NSEventTypeLeftMouseDragged
                        || evType == NSEventTypeRightMouseDragged
                        || evType == NSEventTypeOtherMouseDragged) {
                        if (data->deltaCallback) {
                            const double dx = static_cast<double>([ev deltaX]);
                            const double dy = static_cast<double>([ev deltaY]);
                            if (dx != 0.0 || dy != 0.0) {
                                const double elapsed = CFAbsoluteTimeGetCurrent() - data->lockTimestamp;
                                if (elapsed < 0.025 && (std::fabs(dx) > 160.0 || std::fabs(dy) > 160.0)) {
                                    if ([ev CGEvent]) {
                                        repinCursorIfDrifted(data, CGEventGetLocation([ev CGEvent]), 6.0);
                                    }
                                    return ev;
                                }
                                const double clampedDx = qBound(-450.0, dx, 450.0);
                                const double clampedDy = qBound(-450.0, dy, 450.0);
                                data->deltaCallback(clampedDx, clampedDy);
                            }
                        }
                    }

                    if ([ev CGEvent]) {
                        repinCursorIfDrifted(data, CGEventGetLocation([ev CGEvent]), 6.0);
                    }
                    return ev;
                }];
        }

        if (m_tapData->repinTimer == nil) {
            MouseEventTapData *data = m_tapData;
            NSTimer *timer = [NSTimer timerWithTimeInterval:0.012 repeats:YES block:^(NSTimer * _Nonnull) {
                if (!data || !data->relativeLocked || ![NSApp isActive]) {
                    return;
                }
                CGEventRef curEv = CGEventCreate(NULL);
                if (curEv) {
                    CGPoint loc = CGEventGetLocation(curEv);
                    CFRelease(curEv);
                    repinCursorIfDrifted(data, loc, 6.0);
                }
            }];
            [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSRunLoopCommonModes];
#if !__has_feature(objc_arc)
            [timer retain];
#endif
            m_tapData->repinTimer = timer;
        }
    } else {
        if (m_tapData->repinTimer != nil) {
            [m_tapData->repinTimer invalidate];
#if !__has_feature(objc_arc)
            [m_tapData->repinTimer release];
#endif
            m_tapData->repinTimer = nil;
        }
        if (m_tapData->localMonitor != nil) {
            [NSEvent removeMonitor:m_tapData->localMonitor];
            m_tapData->localMonitor = nil;
        }
        if (m_tapData->latencyActivity != nil) {
            [[NSProcessInfo processInfo] endActivity:m_tapData->latencyActivity];
#if !__has_feature(objc_arc)
            [m_tapData->latencyActivity release];
#endif
            m_tapData->latencyActivity = nil;
        }
        if (m_tapData->relativeLocked) {
            CGAssociateMouseAndMouseCursorPosition(true);
            [NSEvent setMouseCoalescingEnabled:YES];
            m_tapData->relativeLocked = false;
        } else {
            [NSEvent setMouseCoalescingEnabled:YES];
        }
        m_tapData->lockedRect = QRect();
    }
}

void CocoaMouseTap::quitMouseEventTap()
{
    enableMouseEventTap(QRect(), false);
    if (m_tapData) {
        m_tapData->deltaCallback = nullptr;
    }
}
