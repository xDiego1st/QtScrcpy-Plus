#ifndef RECOILMODELS_H
#define RECOILMODELS_H

#include <QList>
#include <QMap>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>
#include <cmath>

namespace Recoil {

struct SprayStage {
    double durationMs = 400.0; // 0 = until burst ends
    double offsetX = 0.0;
    double offsetY = 2.0;
    double delayMs = 10.0;
};

struct RecoilPreset {
    QString name = QStringLiteral("default");
    QString category = QStringLiteral("General");
    QString description;
    bool favorite = false;
    QString triggerMode = QStringLiteral("lmb_ads"); // lmb_ads | lmb_ads_smart | lmb | rmb | mmb | mb4 | mb5 | always
    double offsetY = 1.0;
    double offsetX = 0.0;
    double delaySec = 0.0; // 0 = smooth 10ms base
    double delayMs = 10.0;
    int smoothing = 1; // 1..8
    double startDelayMs = 0.0;
    double maxDurationMs = 0.0;
    double jitterX = 0.0;
    double jitterY = 0.0;
    double jitterDelayPct = 0.0;
    bool useStages = false;
    QVector<SprayStage> stages;
    QString hotkey;

    double effectiveDelayMs() const
    {
        if (delaySec <= 0.0) {
            return qMax(1.0, delayMs > 0.0 ? delayMs : 10.0);
        }
        return qMax(1.0, delaySec * 1000.0);
    }

    double frequencyHz() const
    {
        return 1000.0 / qMax(1.0, effectiveDelayMs());
    }

    double pullRateY(double sens = 1.0, double scopeMult = 1.0) const
    {
        return offsetY * sens * scopeMult * frequencyHz();
    }

    double pullRateX(double sens = 1.0, double scopeMult = 1.0) const
    {
        return offsetX * sens * scopeMult * frequencyHz();
    }
};

struct RecoilHotkeys {
    bool enabled = true;
    QString toggleArm = QStringLiteral("F1");
    QString nextPreset = QStringLiteral("F7");
    QString prevPreset = QStringLiteral("F8");
    QString cycleScope = QStringLiteral("F9");
    QString downDec = QStringLiteral("-");
    QString downInc = QStringLiteral("=");
};

struct RecoilSettings {
    QString theme = QStringLiteral("cyber-tactical");
    QString backend = QStringLiteral("auto");
    QString macosEventMode = QStringLiteral("auto");
    double globalSens = 1.0;
    QString activeScope = QStringLiteral("1x");
    QString activePreset = QStringLiteral("default");
    bool dryRun = false;
    bool showMiniHud = false;
    RecoilHotkeys hotkeys;
};

struct RecoilAppConfig {
    int version = 2;
    RecoilSettings settings;
    QMap<QString, RecoilPreset> presets;
    QMap<QString, QString> keymapLinks; // keymap filename -> preset name
};

struct TrajectoryPoint {
    double x = 0.0;
    double y = 0.0;
    int stageIndex = 1;
};

struct RecoilTelemetry {
    QString state = QStringLiteral("STANDBY"); // STANDBY | ARMED | FIRING | DRY-RUN
    bool armed = false;
    bool firing = false;
    bool dryRun = false;
    int activeStage = 1;
    double burstMs = 0.0;
    double totalPulledX = 0.0;
    double totalPulledY = 0.0;
    double effectiveHz = 0.0;
    double pullRateY = 0.0;
    bool lmbDown = false;
    bool rmbDown = false;
    QString presetName = QStringLiteral("default");
    QString scopeName = QStringLiteral("1x");
    QVector<QPointF> liveTrail;
};

inline double scopeMultiplier(const QString &scope)
{
    if (scope == QStringLiteral("2x")) return 1.35;
    if (scope == QStringLiteral("3x")) return 1.75;
    if (scope == QStringLiteral("4x")) return 2.20;
    if (scope == QStringLiteral("6x")) return 2.80;
    return 1.0;
}

inline QStringList scopeList()
{
    return {
        QStringLiteral("1x"),
        QStringLiteral("2x"),
        QStringLiteral("3x"),
        QStringLiteral("4x"),
        QStringLiteral("6x")
    };
}

inline QStringList hotkeyChoices()
{
    return {
        QStringLiteral("NONE"),
        QStringLiteral("F1"), QStringLiteral("F2"), QStringLiteral("F3"), QStringLiteral("F4"),
        QStringLiteral("F5"), QStringLiteral("F6"), QStringLiteral("F7"), QStringLiteral("F8"),
        QStringLiteral("F9"), QStringLiteral("F10"), QStringLiteral("F11"), QStringLiteral("F12"),
        QStringLiteral("-"), QStringLiteral("="), QStringLiteral("["), QStringLiteral("]"),
        QStringLiteral("CAPSLOCK"), QStringLiteral("MB4"), QStringLiteral("MB5")
    };
}

inline void resolveStageParams(const RecoilPreset &preset, double elapsedMs,
                               int &stageIdxOut, double &oxOut, double &oyOut, double &delayMsOut)
{
    if (!preset.useStages || preset.stages.isEmpty()) {
        stageIdxOut = 1;
        oxOut = preset.offsetX;
        oyOut = preset.offsetY;
        delayMsOut = preset.effectiveDelayMs();
        return;
    }

    double cursor = 0.0;
    for (int i = 0; i < preset.stages.size(); ++i) {
        const SprayStage &st = preset.stages.at(i);
        if (st.durationMs <= 0.0) {
            stageIdxOut = i + 1;
            oxOut = st.offsetX;
            oyOut = st.offsetY;
            delayMsOut = qMax(1.0, st.delayMs);
            return;
        }
        cursor += st.durationMs;
        if (elapsedMs <= cursor) {
            stageIdxOut = i + 1;
            oxOut = st.offsetX;
            oyOut = st.offsetY;
            delayMsOut = qMax(1.0, st.delayMs);
            return;
        }
    }

    const SprayStage &last = preset.stages.last();
    stageIdxOut = preset.stages.size();
    oxOut = last.offsetX;
    oyOut = last.offsetY;
    delayMsOut = qMax(1.0, last.delayMs);
}

inline QVector<TrajectoryPoint> simulatePresetTrajectory(
    const RecoilPreset &preset, double sens = 1.0, const QString &scope = QStringLiteral("1x"),
    double durationMs = 1500.0)
{
    const double mult = qMax(0.05, sens) * scopeMultiplier(scope);
    double effectiveMax = durationMs;
    if (preset.maxDurationMs > 0.0) {
        effectiveMax = qMin(effectiveMax, preset.maxDurationMs);
    }

    QVector<TrajectoryPoint> pts;
    pts.reserve(200);
    pts.push_back({0.0, 0.0, 1});

    double t = preset.startDelayMs;
    double cx = 0.0;
    double cy = 0.0;
    int steps = 0;

    while (t < effectiveMax && steps < 400) {
        int stIdx = 1;
        double ox = 0.0;
        double oy = 0.0;
        double delay = 10.0;
        resolveStageParams(preset, t - preset.startDelayMs, stIdx, ox, oy, delay);
        delay = qMax(1.0, delay);
        cx += ox * mult;
        cy += oy * mult;
        pts.push_back({cx, cy, stIdx});
        t += delay;
        ++steps;
    }
    return pts;
}

} // namespace Recoil

#endif // RECOILMODELS_H
