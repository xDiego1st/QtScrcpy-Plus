#ifndef RECOILENGINE_H
#define RECOILENGINE_H

#include <QElapsedTimer>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QSize>
#include <QTimer>
#include <functional>

#include "recoilmodels.h"

namespace Recoil {

class RecoilEngine : public QObject
{
    Q_OBJECT
public:
    using DeltaDispatchFn = std::function<void(double dx, double dy, bool lmbDown, bool rmbDown)>;

    static RecoilEngine &instance();

    void setDeltaDispatcher(DeltaDispatchFn fn);
    void setGameModeQuery(std::function<bool()> fn);

    bool isArmed() const { return m_armed; }
    void setArmed(bool armed);
    void toggleArmed();

    bool isDryRun() const { return m_dryRun; }
    void setDryRun(bool dryRun);

    QString backendMode() const { return m_backendMode; }
    void setBackendMode(const QString &mode);

    bool showMiniHud() const { return m_showMiniHud; }
    void setShowMiniHud(bool show);

    double globalSens() const { return m_globalSens; }
    void setGlobalSens(double sens);

    QString activeScope() const { return m_scope; }
    void setActiveScope(const QString &scope);
    void cycleScope();

    const RecoilPreset &preset() const { return m_preset; }
    void setPreset(const RecoilPreset &preset);

    const RecoilHotkeys &hotkeys() const { return m_hotkeys; }
    void setHotkeys(const RecoilHotkeys &hk);
    void setPresetHotkeys(const QMap<QString, QString> &presetToHotkey);

    // Input state hooks from VideoForm / Test Pad
    void setVirtualFire(bool firing);
    void notifyMouseButton(Qt::MouseButton button, bool pressed);
    bool handleKeyPress(int qtKey, Qt::KeyboardModifiers mods);
    void handleKeyRelease(int qtKey);

    void resetTelemetry();
    RecoilTelemetry snapshot() const;
    void requestOpenStudio(bool popOut);

signals:
    void telemetryUpdated(const Recoil::RecoilTelemetry &snap);
    void hotkeyActionTriggered(const QString &action, bool shiftHeld);
    void hudStateChanged();
    void openStudioRequested(bool popOut);

private slots:
    void onTick();
    void onTelemetryEmit();

private:
    explicit RecoilEngine(QObject *parent = nullptr);
    ~RecoilEngine() override;

    void pollGlobalInputs(qint64 nowNs);
    bool isPhysicalButtonDown(const QString &button) const;
    bool isPhysicalHotkeyDown(const QString &keyName) const;
    bool isShiftDown() const;
    bool isTriggerActive(bool lmb, bool rmb) const;

    DeltaDispatchFn m_dispatcher;
    std::function<bool()> m_gameModeQuery;

    QTimer m_tickTimer;
    QTimer m_uiEmitTimer;
    QElapsedTimer m_clock;

    RecoilPreset m_preset;
    RecoilHotkeys m_hotkeys;
    QMap<QString, QString> m_presetHotkeys;

    bool m_armed = false;
    bool m_dryRun = false;
    QString m_backendMode = QStringLiteral("auto"); // auto | direct_touch | macos_quartz | dry_run
    bool m_showMiniHud = false;
    double m_globalSens = 1.0;
    QString m_scope = QStringLiteral("1x");
    bool m_virtualFire = false;
    bool m_adsToggled = false;
    qint64 m_rmbPressStartNs = 0;

    // Input button & key state tracked from VideoForm events (universal all buttons/keys)
    QSet<int> m_vfMouseButtons;
    QSet<int> m_vfPressedKeys;

    // Live burst & sub-pixel accumulator state
    bool m_firing = false;
    qint64 m_burstStartNs = 0;
    qint64 m_nextStepNs = 0;
    int m_activeStage = 1;
    double m_burstMs = 0.0;
    double m_accX = 0.0;
    double m_accY = 0.0;
    double m_totalPulledX = 0.0;
    double m_totalPulledY = 0.0;
    double m_effectiveHz = 0.0;
    bool m_lastLmb = false;
    bool m_lastRmb = false;
    QVector<QPointF> m_liveTrail;

    // Hotkey edge detection & hold repeat
    QHash<QString, bool> m_hkPrev;
    QHash<QString, qint64> m_hkLastFireNs;
    QHash<QString, qint64> m_hkPressStartNs;
};

} // namespace Recoil

Q_DECLARE_METATYPE(Recoil::RecoilTelemetry)

#endif // RECOILENGINE_H
