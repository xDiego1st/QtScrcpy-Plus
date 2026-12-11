#include "recoilengine.h"
#include "universalkey.h"

#include <QRandomGenerator>
#include <cmath>

#ifdef Q_OS_MACOS
#include <CoreGraphics/CoreGraphics.h>
#include "macosrecoilbackend.h"
#endif

namespace Recoil {

namespace {

double randSym(double magnitude)
{
    if (magnitude <= 0.0) return 0.0;
    const double u = QRandomGenerator::global()->generateDouble() * 2.0 - 1.0;
    return u * magnitude;
}

} // namespace

RecoilEngine &RecoilEngine::instance()
{
    static RecoilEngine inst;
    return inst;
}

RecoilEngine::RecoilEngine(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<Recoil::RecoilTelemetry>("Recoil::RecoilTelemetry");
    m_clock.start();
    m_liveTrail.push_back(QPointF(0.0, 0.0));

    m_tickTimer.setTimerType(Qt::PreciseTimer);
    m_tickTimer.setInterval(2); // 500Hz precision scheduler
    connect(&m_tickTimer, &QTimer::timeout, this, &RecoilEngine::onTick);
    m_tickTimer.start();

    m_uiEmitTimer.setInterval(33); // 30Hz smooth HUD telemetry updates
    connect(&m_uiEmitTimer, &QTimer::timeout, this, &RecoilEngine::onTelemetryEmit);
    m_uiEmitTimer.start();

#ifdef Q_OS_MACOS
    MacOSRecoilBackend::instance().installEventMonitors();
#endif
}

RecoilEngine::~RecoilEngine()
{
#ifdef Q_OS_MACOS
    MacOSRecoilBackend::instance().shutdown();
#endif
}

void RecoilEngine::setDeltaDispatcher(DeltaDispatchFn fn)
{
    m_dispatcher = std::move(fn);
}

void RecoilEngine::setGameModeQuery(std::function<bool()> fn)
{
    m_gameModeQuery = std::move(fn);
}

void RecoilEngine::setArmed(bool armed)
{
    if (m_armed == armed) return;
    m_armed = armed;
    if (!m_armed) {
        m_firing = false;
        m_burstMs = 0.0;
        m_accX = 0.0;
        m_accY = 0.0;
#ifdef Q_OS_MACOS
        MacOSRecoilBackend::instance().setFiringState(false);
#endif
    }
    emit hudStateChanged();
    emit telemetryUpdated(snapshot());
}

void RecoilEngine::toggleArmed()
{
    setArmed(!m_armed);
}

void RecoilEngine::setDryRun(bool dryRun)
{
    if (m_dryRun == dryRun) return;
    m_dryRun = dryRun;
    if (dryRun) {
        m_backendMode = QStringLiteral("dry_run");
#ifdef Q_OS_MACOS
        MacOSRecoilBackend::instance().setFiringState(false);
#endif
    } else if (m_backendMode == QStringLiteral("dry_run")) {
        m_backendMode = QStringLiteral("auto");
    }
    emit hudStateChanged();
    emit telemetryUpdated(snapshot());
}

void RecoilEngine::setBackendMode(const QString &mode)
{
    const QString m = mode.trimmed().toLower();
    QString normalized = QStringLiteral("auto");
    if (m == QStringLiteral("direct_touch") || m == QStringLiteral("macos_quartz")
        || m == QStringLiteral("dry_run") || m == QStringLiteral("auto")) {
        normalized = m;
    }
    const bool dry = (normalized == QStringLiteral("dry_run"));
    if (m_backendMode == normalized && m_dryRun == dry) return;
    m_backendMode = normalized;
    m_dryRun = dry;
    emit hudStateChanged();
    emit telemetryUpdated(snapshot());
}

void RecoilEngine::setShowMiniHud(bool show)
{
    if (m_showMiniHud == show) return;
    m_showMiniHud = show;
    emit hudStateChanged();
}

void RecoilEngine::setGlobalSens(double sens)
{
    m_globalSens = qBound(0.1, sens, 5.0);
    emit hudStateChanged();
}

void RecoilEngine::setActiveScope(const QString &scope)
{
    if (scopeList().contains(scope)) {
        m_scope = scope;
        emit hudStateChanged();
        emit telemetryUpdated(snapshot());
    }
}

void RecoilEngine::cycleScope()
{
    const QStringList list = scopeList();
    int idx = list.indexOf(m_scope);
    idx = (idx + 1) % list.size();
    setActiveScope(list.at(idx));
}

void RecoilEngine::setPreset(const RecoilPreset &preset)
{
    m_preset = preset;
    emit hudStateChanged();
    emit telemetryUpdated(snapshot());
}

void RecoilEngine::setHotkeys(const RecoilHotkeys &hk)
{
    m_hotkeys = hk;
}

void RecoilEngine::setPresetHotkeys(const QMap<QString, QString> &presetToHotkey)
{
    m_presetHotkeys = presetToHotkey;
}

void RecoilEngine::setVirtualFire(bool firing)
{
    m_virtualFire = firing;
    if (firing && !m_armed) {
        m_armed = true;
    }
}

void RecoilEngine::notifyMouseButton(Qt::MouseButton button, bool pressed)
{
    if (button == Qt::NoButton) return;
    if (pressed) {
        m_vfMouseButtons.insert(static_cast<int>(button));
        if (m_hotkeys.enabled) {
            const QString tok = UniversalInput::tokenFromMouseButton(button);
            if (!tok.isEmpty()) {
                const qint64 nowNs = m_clock.nsecsElapsed();
                auto checkMouseHk = [&](const QString &action, const QString &bound) -> bool {
                    if (bound.isEmpty() || bound.compare(QStringLiteral("NONE"), Qt::CaseInsensitive) == 0) return false;
                    if (tok.compare(bound, Qt::CaseInsensitive) != 0) return false;
                    const qint64 lastNs = m_hkLastFireNs.value(action, 0);
                    if ((nowNs - lastNs) < 160000000LL) return true;
                    m_hkLastFireNs.insert(action, nowNs);
                    emit hotkeyActionTriggered(action, isShiftDown());
                    return true;
                };
                if (checkMouseHk(QStringLiteral("toggle_arm"), m_hotkeys.toggleArm)) return;
                if (checkMouseHk(QStringLiteral("next_preset"), m_hotkeys.nextPreset)) return;
                if (checkMouseHk(QStringLiteral("prev_preset"), m_hotkeys.prevPreset)) return;
                if (checkMouseHk(QStringLiteral("cycle_scope"), m_hotkeys.cycleScope)) return;
                if (checkMouseHk(QStringLiteral("down_dec"), m_hotkeys.downDec)) return;
                if (checkMouseHk(QStringLiteral("down_inc"), m_hotkeys.downInc)) return;
                for (auto it = m_presetHotkeys.constBegin(); it != m_presetHotkeys.constEnd(); ++it) {
                    if (checkMouseHk(QStringLiteral("preset:") + it.key(), it.value())) return;
                }
            }
        }
    } else {
        m_vfMouseButtons.remove(static_cast<int>(button));
    }
}

void RecoilEngine::handleKeyRelease(int qtKey)
{
    m_vfPressedKeys.remove(qtKey);
}

bool RecoilEngine::handleKeyPress(int qtKey, Qt::KeyboardModifiers mods)
{
    m_vfPressedKeys.insert(qtKey);
    if (!m_hotkeys.enabled) return false;
    const QString name = UniversalInput::tokenFromQtKey(qtKey, mods);
    if (name.isEmpty()) return false;

    const bool shiftHeld = mods.testFlag(Qt::ShiftModifier);
    const qint64 nowNs = m_clock.nsecsElapsed();

    auto triggerIfMatch = [&](const QString &action, const QString &bound) -> bool {
        if (bound.isEmpty() || bound.compare(QStringLiteral("NONE"), Qt::CaseInsensitive) == 0) {
            return false;
        }
        if (name.compare(bound, Qt::CaseInsensitive) != 0) {
            return false;
        }
        // Debounce against macOS global poll firing the same press twice
        const qint64 lastNs = m_hkLastFireNs.value(action, 0);
        if ((nowNs - lastNs) < 120000000LL) {
            return true;
        }
        m_hkLastFireNs.insert(action, nowNs);
        emit hotkeyActionTriggered(action, shiftHeld);
        return true;
    };

    if (triggerIfMatch(QStringLiteral("toggle_arm"), m_hotkeys.toggleArm)) return true;
    if (triggerIfMatch(QStringLiteral("next_preset"), m_hotkeys.nextPreset)) return true;
    if (triggerIfMatch(QStringLiteral("prev_preset"), m_hotkeys.prevPreset)) return true;
    if (triggerIfMatch(QStringLiteral("cycle_scope"), m_hotkeys.cycleScope)) return true;
    if (triggerIfMatch(QStringLiteral("down_dec"), m_hotkeys.downDec)) return true;
    if (triggerIfMatch(QStringLiteral("down_inc"), m_hotkeys.downInc)) return true;
    for (auto it = m_presetHotkeys.constBegin(); it != m_presetHotkeys.constEnd(); ++it) {
        if (triggerIfMatch(QStringLiteral("preset:") + it.key(), it.value())) return true;
    }
    return false;
}

void RecoilEngine::resetTelemetry()
{
    m_totalPulledX = 0.0;
    m_totalPulledY = 0.0;
    m_burstMs = 0.0;
    m_liveTrail.clear();
    m_liveTrail.push_back(QPointF(0.0, 0.0));
    emit telemetryUpdated(snapshot());
}

void RecoilEngine::requestOpenStudio(bool popOut)
{
    emit openStudioRequested(popOut);
}

RecoilTelemetry RecoilEngine::snapshot() const
{
    RecoilTelemetry snap;
    snap.armed = m_armed;
    snap.firing = m_firing;
    snap.dryRun = m_dryRun;
    if (m_firing) {
        snap.state = m_dryRun ? QStringLiteral("DRY-RUN") : QStringLiteral("FIRING");
    } else if (m_armed) {
        snap.state = m_dryRun ? QStringLiteral("DRY-RUN") : QStringLiteral("ARMED");
    } else {
        snap.state = QStringLiteral("STANDBY");
    }
    snap.activeStage = m_activeStage;
    snap.burstMs = m_burstMs;
    snap.totalPulledX = m_totalPulledX;
    snap.totalPulledY = m_totalPulledY;
    snap.effectiveHz = m_effectiveHz;
    snap.pullRateY = m_preset.pullRateY(m_globalSens, scopeMultiplier(m_scope));
    snap.lmbDown = m_lastLmb;
    snap.rmbDown = m_lastRmb;
    snap.presetName = m_preset.name;
    snap.scopeName = m_scope;
    snap.liveTrail = m_liveTrail;
    return snap;
}

bool RecoilEngine::isPhysicalButtonDown(const QString &button) const
{
    const Qt::MouseButton qtBtn = UniversalInput::mouseButtonFromToken(button);
    if (qtBtn != Qt::NoButton && m_vfMouseButtons.contains(static_cast<int>(qtBtn))) {
        return true;
    }

#ifdef Q_OS_MACOS
    const int mbIdx = UniversalInput::macMouseButtonIndexFromToken(button);
    if (mbIdx >= 0) {
        return MacOSRecoilBackend::instance().isMouseButtonDown(mbIdx);
    }
#endif
    return false;
}

bool RecoilEngine::isPhysicalHotkeyDown(const QString &keyName) const
{
    const QString k = keyName.trimmed().toUpper();
    if (k.isEmpty() || k == QStringLiteral("NONE")) return false;

    if (UniversalInput::mouseButtonFromToken(k) != Qt::NoButton) {
        return isPhysicalButtonDown(k);
    }

    const int qtKey = UniversalInput::qtKeyFromToken(k);
    if (qtKey != 0 && m_vfPressedKeys.contains(qtKey)) {
        return true;
    }

#ifdef Q_OS_MACOS
    const int kc = UniversalInput::macKeycodeFromToken(k);
    if (kc >= 0) {
        return CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, static_cast<CGKeyCode>(kc));
    }
#endif
    return false;
}

bool RecoilEngine::isShiftDown() const
{
    if (m_vfPressedKeys.contains(Qt::Key_Shift)) return true;
#ifdef Q_OS_MACOS
    return MacOSRecoilBackend::instance().isShiftDown();
#else
    return false;
#endif
}

bool RecoilEngine::isTriggerActive(bool lmb, bool rmb) const
{
    if (m_virtualFire) return true;
    const QString &m = m_preset.triggerMode;
    if (m == QStringLiteral("always")) return true;
    if (m == QStringLiteral("lmb_ads")) return rmb && lmb;
    if (m == QStringLiteral("lmb_ads_smart")) return lmb && (rmb || m_adsToggled);
    if (m == QStringLiteral("rmb")) return rmb;
    if (m == QStringLiteral("mmb")) return isPhysicalButtonDown(QStringLiteral("MMB"));
    if (m == QStringLiteral("mb4")) return isPhysicalButtonDown(QStringLiteral("MB4"));
    if (m == QStringLiteral("mb5")) return isPhysicalButtonDown(QStringLiteral("MB5"));
    if (m.startsWith(QStringLiteral("custom:"))) {
        return isPhysicalHotkeyDown(m.mid(7));
    }
    if (m.startsWith(QStringLiteral("ads_custom:"))) {
        return (rmb || m_adsToggled) && isPhysicalHotkeyDown(m.mid(11));
    }
    return lmb;
}

void RecoilEngine::pollGlobalInputs(qint64 nowNs)
{
    if (!m_hotkeys.enabled) return;

    QList<QPair<QString, QString>> bindings = {
        {QStringLiteral("toggle_arm"), m_hotkeys.toggleArm},
        {QStringLiteral("next_preset"), m_hotkeys.nextPreset},
        {QStringLiteral("prev_preset"), m_hotkeys.prevPreset},
        {QStringLiteral("cycle_scope"), m_hotkeys.cycleScope},
        {QStringLiteral("down_dec"), m_hotkeys.downDec},
        {QStringLiteral("down_inc"), m_hotkeys.downInc},
    };
    for (auto it = m_presetHotkeys.constBegin(); it != m_presetHotkeys.constEnd(); ++it) {
        if (!it.value().isEmpty() && it.value().compare(QStringLiteral("NONE"), Qt::CaseInsensitive) != 0) {
            bindings.push_back({QStringLiteral("preset:") + it.key(), it.value()});
        }
    }

    for (const auto &b : bindings) {
        if (b.second.isEmpty() || b.second.compare(QStringLiteral("NONE"), Qt::CaseInsensitive) == 0) {
            continue;
        }
        const QString &act = b.first;
        const bool pressed = isPhysicalHotkeyDown(b.second);
        const bool wasPressed = m_hkPrev.value(act, false);
        m_hkPrev.insert(act, pressed);

        if (act == QStringLiteral("down_dec") || act == QStringLiteral("down_inc")) {
            if (!pressed) {
                m_hkPressStartNs.remove(act);
                continue;
            }
            const qint64 lastNs = m_hkLastFireNs.value(act, 0);
            bool fire = false;
            if (!wasPressed) {
                m_hkPressStartNs.insert(act, nowNs);
                if ((nowNs - lastNs) >= 60000000LL) fire = true;
            } else {
                const qint64 heldNs = nowNs - m_hkPressStartNs.value(act, nowNs);
                if (heldNs >= 320000000LL && (nowNs - lastNs) >= 70000000LL) fire = true;
            }
            if (fire) {
                m_hkLastFireNs.insert(act, nowNs);
                emit hotkeyActionTriggered(act, isShiftDown());
            }
        } else {
            if (pressed && !wasPressed) {
                const qint64 lastNs = m_hkLastFireNs.value(act, 0);
                if ((nowNs - lastNs) >= 180000000LL) {
                    m_hkLastFireNs.insert(act, nowNs);
                    emit hotkeyActionTriggered(act, isShiftDown());
                }
            }
        }
    }
}

void RecoilEngine::onTick()
{
    const qint64 nowNs = m_clock.nsecsElapsed();
    pollGlobalInputs(nowNs);

    const bool lmb = isPhysicalButtonDown(QStringLiteral("left"));
    const bool rmb = isPhysicalButtonDown(QStringLiteral("right"));

    // Smart Mobile ADS tracking: short tap on RMB toggles ADS on/off; long hold (>240ms) acts as Hold-ADS
    if (rmb && !m_lastRmb) {
        m_rmbPressStartNs = nowNs;
        m_adsToggled = !m_adsToggled;
    } else if (!rmb && m_lastRmb) {
        if ((nowNs - m_rmbPressStartNs) > 240000000LL) {
            m_adsToggled = false;
        }
    }

    m_lastLmb = lmb;
    m_lastRmb = rmb;

    if (!m_armed) {
        if (m_firing) {
            m_firing = false;
#ifdef Q_OS_MACOS
            MacOSRecoilBackend::instance().setFiringState(false);
#endif
            emit hudStateChanged();
        }
        return;
    }

    // Never block FIRING transition on game-mode query so Hybrid (Direct Touch + macOS Quartz)
    // and live visualizer always respond immediately when ARMED + trigger is held.
    const bool trig = isTriggerActive(lmb, rmb);

    if (!trig) {
        if (m_firing) {
            m_firing = false;
            m_accX = 0.0;
            m_accY = 0.0;
#ifdef Q_OS_MACOS
            MacOSRecoilBackend::instance().setFiringState(false);
#endif
            emit hudStateChanged();
        }
        return;
    }

    if (!m_firing) {
        m_firing = true;
        m_burstStartNs = nowNs;
        m_nextStepNs = nowNs;
        m_burstMs = 0.0;
        m_accX = 0.0;
        m_accY = 0.0;
        m_totalPulledX = 0.0;
        m_totalPulledY = 0.0;
        m_liveTrail.clear();
        m_liveTrail.push_back(QPointF(0.0, 0.0));
#ifdef Q_OS_MACOS
        const bool inDirectTouch = (m_gameModeQuery && m_gameModeQuery());
        const bool useQuartz = !m_dryRun && !m_virtualFire
            && (m_backendMode == QStringLiteral("macos_quartz")
                || (m_backendMode == QStringLiteral("auto") && !inDirectTouch));
        MacOSRecoilBackend::instance().setDirectTouchBypass(
            inDirectTouch && m_backendMode != QStringLiteral("macos_quartz"));
        MacOSRecoilBackend::instance().setFiringState(useQuartz);
#endif
        emit hudStateChanged();
    }

    const double elapsedMs = static_cast<double>(nowNs - m_burstStartNs) / 1e6;
    m_burstMs = elapsedMs;

    if (elapsedMs < m_preset.startDelayMs) {
        return;
    }
    if (m_preset.maxDurationMs > 0.0 && elapsedMs > m_preset.maxDurationMs) {
        return;
    }
    if (nowNs < m_nextStepNs) {
        return;
    }

    int stIdx = 1;
    double ox = 0.0;
    double oy = 0.0;
    double baseDelayMs = 10.0;
    resolveStageParams(m_preset, elapsedMs - m_preset.startDelayMs, stIdx, ox, oy, baseDelayMs);
    m_activeStage = stIdx;

    const int smooth = qBound(1, m_preset.smoothing, 8);
    double subDelayMs = qMax(1.0, baseDelayMs / static_cast<double>(smooth));
    if (m_preset.jitterDelayPct > 0.0) {
        subDelayMs *= (1.0 + randSym(m_preset.jitterDelayPct / 100.0));
        subDelayMs = qMax(1.0, subDelayMs);
    }

    m_effectiveHz = 1000.0 / subDelayMs;
    m_nextStepNs = nowNs + static_cast<qint64>(subDelayMs * 1e6);

    const double mult = qMax(0.05, m_globalSens) * scopeMultiplier(m_scope);
    const double stepX = (ox * mult + randSym(m_preset.jitterX)) / static_cast<double>(smooth);
    const double stepY = (oy * mult + randSym(m_preset.jitterY)) / static_cast<double>(smooth);

    m_accX += stepX;
    m_accY += stepY;

    // Dispatch sub-pixel smooth delta directly (InputConvertGame accepts float sub-pixel deltas)
    const double emitDx = m_accX;
    const double emitDy = m_accY;
    m_accX = 0.0;
    m_accY = 0.0;

    m_totalPulledX += emitDx;
    m_totalPulledY += emitDy;
    if (m_liveTrail.size() >= 220) {
        m_liveTrail.removeFirst();
    }
    m_liveTrail.push_back(QPointF(m_totalPulledX, m_totalPulledY));

    if (!m_dryRun && m_backendMode != QStringLiteral("dry_run") && !m_virtualFire && m_dispatcher) {
        m_dispatcher(emitDx, emitDy, lmb, rmb);
    }
}

void RecoilEngine::onTelemetryEmit()
{
    emit telemetryUpdated(snapshot());
}

} // namespace Recoil
