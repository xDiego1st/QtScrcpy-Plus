#ifndef MACOSRECOILBACKEND_H
#define MACOSRECOILBACKEND_H

#include <QtGlobal>

#ifdef Q_OS_MACOS

namespace Recoil {

class MacOSRecoilBackend
{
public:
    static MacOSRecoilBackend &instance();

    void installEventMonitors();
    void shutdown();

    bool isMouseButtonDown(int buttonIndex) const;
    bool isShiftDown() const;

    bool canPostEvents() const;
    bool canListenGlobalKeys() const;
    void requestPermissions();

    bool moveCursorRelativeFloat(double dx, double dy, bool lmbDown);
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
