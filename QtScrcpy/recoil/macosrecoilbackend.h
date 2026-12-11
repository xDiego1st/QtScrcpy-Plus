#ifndef MACOSRECOILBACKEND_H
#define MACOSRECOILBACKEND_H

#include <QString>
#include <QtGlobal>

#ifdef Q_OS_MACOS

namespace Recoil {

struct CursorTestResult {
    bool moved = false;
    double actualDx = 0.0;
    double actualDy = 0.0;
    bool accessibilityTrusted = false;
    bool eventTapActive = false;
    QString message;
};

class MacOSRecoilBackend
{
public:
    static MacOSRecoilBackend &instance();

    void installEventMonitors();
    void shutdown();

    bool isMouseButtonDown(int buttonIndex) const;
    bool isShiftDown() const;

    bool isAccessibilityTrusted() const;
    bool canPostEvents() const;
    bool canListenGlobalKeys() const;
    bool isEventTapActive() const;
    void requestPermissions();
    bool ensureEventTap();

    void setFiringState(bool active);
    void setDirectTouchBypass(bool bypass);
    bool queueRecoil(double dx, double dy, bool lmbDown, bool rmbDown, bool deltaOnlyLock = false);
    CursorTestResult testCursorMove(int dy = 25);
    void resetAccumulator();

private:
    MacOSRecoilBackend();
    ~MacOSRecoilBackend();
    MacOSRecoilBackend(const MacOSRecoilBackend &) = delete;
    MacOSRecoilBackend &operator=(const MacOSRecoilBackend &) = delete;

    struct Impl;
    Impl *m_impl = nullptr;
};

} // namespace Recoil

#endif // Q_OS_MACOS

#endif // MACOSRECOILBACKEND_H
