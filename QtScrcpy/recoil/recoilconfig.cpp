#include "recoilconfig.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

namespace Recoil {

RecoilConfigStore::RecoilConfigStore()
{
    const QString xdg = QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME")).trimmed();
    if (!xdg.isEmpty()) {
        m_configDir = QDir(xdg).filePath(QStringLiteral("nrtui"));
    } else {
        m_configDir = QDir::home().filePath(QStringLiteral(".config/nrtui"));
    }
    m_configFile = QDir(m_configDir).filePath(QStringLiteral("settings.json"));
}

QString RecoilConfigStore::configFilePath() const
{
    return m_configFile;
}

QMap<QString, QVector<SprayStage>> RecoilConfigStore::stageTemplates()
{
    QMap<QString, QVector<SprayStage>> t;
    t.insert(QStringLiteral("Linear Pull"), {
        {0.0, 0.0, 2.5, 10.0}
    });
    t.insert(QStringLiteral("Vertical Ramp (AR)"), {
        {250.0, 0.0, 3.2, 10.0},
        {650.0, -0.3, 2.6, 10.0},
        {0.0, 0.4, 2.2, 10.0}
    });
    t.insert(QStringLiteral("Heavy AK 7-Shape"), {
        {300.0, 0.0, 4.5, 10.0},
        {450.0, -1.4, 3.2, 10.0},
        {550.0, 1.6, 2.6, 10.0},
        {0.0, -1.1, 2.2, 10.0}
    });
    t.insert(QStringLiteral("Sustained LMG"), {
        {400.0, 0.2, 3.8, 10.0},
        {900.0, -0.5, 3.4, 10.0},
        {0.0, 0.5, 3.0, 10.0}
    });
    return t;
}

QMap<QString, RecoilPreset> RecoilConfigStore::defaultPresets()
{
    QMap<QString, RecoilPreset> map;
    auto add = [&map](const RecoilPreset &p) { map.insert(p.name, p); };

    {
        RecoilPreset p;
        p.name = QStringLiteral("default");
        p.category = QStringLiteral("General");
        p.description = QStringLiteral("Balanced universal baseline profile");
        p.favorite = false;
        p.triggerMode = QStringLiteral("lmb_ads");
        p.offsetY = 1.0;
        p.offsetX = 0.0;
        p.delaySec = 0.0;
        p.delayMs = 10.0;
        p.smoothing = 1;
        add(p);
    }
    {
        RecoilPreset p;
        p.name = QStringLiteral("M416 / Balanced AR");
        p.category = QStringLiteral("AR");
        p.description = QStringLiteral("Smooth medium vertical control with light horizontal drift");
        p.favorite = true;
        p.triggerMode = QStringLiteral("lmb_ads");
        p.offsetY = 2.6;
        p.offsetX = -0.15;
        p.delaySec = 0.0;
        p.delayMs = 10.0;
        p.smoothing = 2;
        p.jitterX = 0.1;
        p.jitterY = 0.15;
        p.jitterDelayPct = 5.0;
        p.stages = {
            {280.0, 0.0, 3.0, 10.0},
            {700.0, -0.25, 2.5, 10.0},
            {0.0, 0.3, 2.2, 10.0}
        };
        add(p);
    }
    {
        RecoilPreset p;
        p.name = QStringLiteral("AKM / Heavy AR");
        p.category = QStringLiteral("AR");
        p.description = QStringLiteral("Strong initial kick with 4-stage horizontal spray compensation");
        p.favorite = true;
        p.triggerMode = QStringLiteral("lmb_ads");
        p.offsetY = 4.0;
        p.offsetX = 0.0;
        p.delaySec = 0.0;
        p.delayMs = 10.0;
        p.smoothing = 2;
        p.jitterX = 0.15;
        p.jitterY = 0.2;
        p.jitterDelayPct = 6.0;
        p.stages = {
            {300.0, 0.0, 4.5, 10.0},
            {450.0, -1.4, 3.2, 10.0},
            {550.0, 1.6, 2.6, 10.0},
            {0.0, -1.1, 2.2, 10.0}
        };
        add(p);
    }
    {
        RecoilPreset p;
        p.name = QStringLiteral("DMR / Rapid Tap");
        p.category = QStringLiteral("DMR");
        p.description = QStringLiteral("Starts after initial shot for clean semi-auto follow-ups");
        p.favorite = false;
        p.triggerMode = QStringLiteral("lmb_ads");
        p.offsetY = 4.8;
        p.offsetX = 0.0;
        p.delaySec = 0.018;
        p.delayMs = 18.0;
        p.smoothing = 1;
        p.startDelayMs = 45.0;
        add(p);
    }
    {
        RecoilPreset p;
        p.name = QStringLiteral("UMP45 / Tight SMG");
        p.category = QStringLiteral("SMG");
        p.description = QStringLiteral("Fast low-recoil close-quarters spray");
        p.triggerMode = QStringLiteral("lmb_ads");
        p.offsetY = 1.5;
        p.offsetX = 0.0;
        p.delaySec = 0.008;
        p.delayMs = 8.0;
        p.smoothing = 2;
        p.jitterY = 0.1;
        add(p);
    }
    {
        RecoilPreset p;
        p.name = QStringLiteral("M249 / Sustained LMG");
        p.category = QStringLiteral("LMG");
        p.description = QStringLiteral("High-capacity sustained suppression with drift counter");
        p.triggerMode = QStringLiteral("lmb_ads");
        p.offsetY = 3.5;
        p.offsetX = 0.2;
        p.delaySec = 0.0;
        p.delayMs = 10.0;
        p.smoothing = 3;
        p.maxDurationMs = 4500.0;
        p.stages = {
            {400.0, 0.2, 3.8, 10.0},
            {900.0, -0.5, 3.4, 10.0},
            {0.0, 0.5, 3.0, 10.0}
        };
        add(p);
    }
    {
        RecoilPreset p;
        p.name = QStringLiteral("QtScrcpy / Mobile AR");
        p.category = QStringLiteral("Mobile");
        p.description = QStringLiteral("Tuned for Android mirroring via QtScrcpy cursor drag on macOS");
        p.favorite = true;
        p.triggerMode = QStringLiteral("lmb_ads");
        p.offsetY = 3.2;
        p.offsetX = 0.0;
        p.delaySec = 0.012;
        p.delayMs = 12.0;
        p.smoothing = 3;
        p.maxDurationMs = 2500.0;
        add(p);
    }
    return map;
}

RecoilPreset RecoilConfigStore::presetFromJson(const QString &name, const QJsonObject &obj)
{
    RecoilPreset p;
    p.name = name;

    if (obj.contains(QStringLiteral("offset_y")) || obj.contains(QStringLiteral("delay_ms"))
        || obj.contains(QStringLiteral("delay_sec"))) {
        p.category = obj.value(QStringLiteral("category")).toString(QStringLiteral("General"));
        p.description = obj.value(QStringLiteral("description")).toString();
        p.favorite = obj.value(QStringLiteral("favorite")).toBool(false);
        p.triggerMode = obj.value(QStringLiteral("trigger_mode")).toString();
        if (p.triggerMode.isEmpty()) {
            p.triggerMode = obj.value(QStringLiteral("ads")).toBool(false)
                ? QStringLiteral("lmb_ads")
                : QStringLiteral("lmb");
        }
        p.offsetY = obj.value(QStringLiteral("offset_y")).toDouble(2.0);
        p.offsetX = obj.value(QStringLiteral("offset_x")).toDouble(0.0);
        if (obj.contains(QStringLiteral("delay_sec"))) {
            p.delaySec = qMax(0.0, obj.value(QStringLiteral("delay_sec")).toDouble(0.0));
            p.delayMs = (p.delaySec <= 0.0) ? 10.0 : qMax(1.0, p.delaySec * 1000.0);
        } else {
            p.delayMs = qMax(1.0, obj.value(QStringLiteral("delay_ms")).toDouble(10.0));
            p.delaySec = std::round((p.delayMs / 1000.0) * 10000.0) / 10000.0;
        }
        p.smoothing = qBound(1, obj.value(QStringLiteral("smoothing")).toInt(2), 8);
        p.startDelayMs = qMax(0.0, obj.value(QStringLiteral("start_delay_ms")).toDouble(0.0));
        p.maxDurationMs = qMax(0.0, obj.value(QStringLiteral("max_duration_ms")).toDouble(0.0));
        p.jitterX = qMax(0.0, obj.value(QStringLiteral("jitter_x")).toDouble(0.0));
        p.jitterY = qMax(0.0, obj.value(QStringLiteral("jitter_y")).toDouble(0.0));
        p.jitterDelayPct = qBound(0.0, obj.value(QStringLiteral("jitter_delay_pct")).toDouble(0.0), 50.0);
        p.useStages = obj.value(QStringLiteral("use_stages")).toBool(false);
        p.hotkey = obj.value(QStringLiteral("hotkey")).toString();

        const QJsonArray stArr = obj.value(QStringLiteral("stages")).toArray();
        for (const QJsonValue &v : stArr) {
            if (!v.isObject()) continue;
            const QJsonObject so = v.toObject();
            SprayStage st;
            st.durationMs = qMax(0.0, so.value(QStringLiteral("duration_ms")).toDouble(400.0));
            st.offsetX = so.value(QStringLiteral("offset_x")).toDouble(0.0);
            st.offsetY = so.value(QStringLiteral("offset_y")).toDouble(2.0);
            st.delayMs = qMax(1.0, so.value(QStringLiteral("delay_ms")).toDouble(10.0));
            p.stages.push_back(st);
        }
        return p;
    }

    // Legacy v1 migration: {ads, delay, offset}
    const double legacyDelay = obj.value(QStringLiteral("delay")).toVariant().toDouble();
    const double legacyOffset = obj.value(QStringLiteral("offset")).toVariant().toDouble();
    const bool legacyAds = obj.value(QStringLiteral("ads")).toBool(false);
    p.category = QStringLiteral("Legacy");
    p.description = QStringLiteral("Migrated from nrtui v1 config");
    p.triggerMode = legacyAds ? QStringLiteral("lmb_ads") : QStringLiteral("lmb");
    p.offsetY = (legacyOffset != 0.0) ? legacyOffset : 2.0;
    p.offsetX = 0.0;
    p.delayMs = qMax(1.0, (legacyDelay > 0.0 ? legacyDelay : 1.0) * 10.0);
    p.delaySec = std::round((p.delayMs / 1000.0) * 10000.0) / 10000.0;
    return p;
}

QJsonObject RecoilConfigStore::presetToJson(const RecoilPreset &p)
{
    auto r3 = [](double v) { return std::round(v * 1000.0) / 1000.0; };
    auto r2 = [](double v) { return std::round(v * 100.0) / 100.0; };
    auto r4 = [](double v) { return std::round(v * 10000.0) / 10000.0; };

    QJsonObject o;
    o.insert(QStringLiteral("category"), p.category);
    o.insert(QStringLiteral("description"), p.description);
    o.insert(QStringLiteral("favorite"), p.favorite);
    o.insert(QStringLiteral("trigger_mode"), p.triggerMode);
    o.insert(QStringLiteral("ads"), p.triggerMode == QStringLiteral("lmb_ads"));
    o.insert(QStringLiteral("offset_y"), r3(p.offsetY));
    o.insert(QStringLiteral("offset_x"), r3(p.offsetX));
    o.insert(QStringLiteral("delay_sec"), r4(qMax(0.0, p.delaySec)));
    o.insert(QStringLiteral("delay_ms"), r2(p.effectiveDelayMs()));
    o.insert(QStringLiteral("smoothing"), qBound(1, p.smoothing, 8));
    o.insert(QStringLiteral("start_delay_ms"), r2(qMax(0.0, p.startDelayMs)));
    o.insert(QStringLiteral("max_duration_ms"), r2(qMax(0.0, p.maxDurationMs)));
    o.insert(QStringLiteral("jitter_x"), r3(qMax(0.0, p.jitterX)));
    o.insert(QStringLiteral("jitter_y"), r3(qMax(0.0, p.jitterY)));
    o.insert(QStringLiteral("jitter_delay_pct"), r2(qBound(0.0, p.jitterDelayPct, 50.0)));
    o.insert(QStringLiteral("use_stages"), p.useStages);

    QJsonArray stagesArr;
    for (const SprayStage &st : p.stages) {
        QJsonObject so;
        so.insert(QStringLiteral("duration_ms"), r2(qMax(0.0, st.durationMs)));
        so.insert(QStringLiteral("offset_x"), r3(st.offsetX));
        so.insert(QStringLiteral("offset_y"), r3(st.offsetY));
        so.insert(QStringLiteral("delay_ms"), r2(qMax(1.0, st.delayMs)));
        stagesArr.append(so);
    }
    o.insert(QStringLiteral("stages"), stagesArr);
    o.insert(QStringLiteral("hotkey"), p.hotkey);
    return o;
}

bool RecoilConfigStore::load()
{
    QDir().mkpath(m_configDir);
    QFile f(m_configFile);
    if (!f.exists()) {
        m_config = RecoilAppConfig();
        m_config.presets = defaultPresets();
        save();
        return true;
    }

    if (!f.open(QIODevice::ReadOnly)) {
        m_config = RecoilAppConfig();
        m_config.presets = defaultPresets();
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();

    if (!doc.isObject()) {
        m_config = RecoilAppConfig();
        m_config.presets = defaultPresets();
        return false;
    }

    const QJsonObject root = doc.object();
    m_config = RecoilAppConfig();

    if (root.value(QStringLiteral("version")).toInt() == 2 && root.contains(QStringLiteral("presets"))) {
        const QJsonObject so = root.value(QStringLiteral("settings")).toObject();
        m_config.settings.theme = so.value(QStringLiteral("theme")).toString(QStringLiteral("cyber-tactical"));
        m_config.settings.backend = so.value(QStringLiteral("backend")).toString(QStringLiteral("auto"));
        m_config.settings.macosEventMode = so.value(QStringLiteral("macos_event_mode")).toString(QStringLiteral("auto"));
        m_config.settings.globalSens = qBound(0.1, so.value(QStringLiteral("global_sens")).toDouble(1.0), 5.0);
        const QString sc = so.value(QStringLiteral("active_scope")).toString(QStringLiteral("1x"));
        m_config.settings.activeScope = scopeList().contains(sc) ? sc : QStringLiteral("1x");
        m_config.settings.activePreset = so.value(QStringLiteral("active_preset")).toString(QStringLiteral("default"));
        m_config.settings.dryRun = so.value(QStringLiteral("dry_run")).toBool(false);
        m_config.settings.showMiniHud = so.value(QStringLiteral("show_mini_hud")).toBool(false);

        const QJsonObject hk = so.value(QStringLiteral("hotkeys")).toObject();
        m_config.settings.hotkeys.enabled = hk.value(QStringLiteral("enabled")).toBool(true);
        m_config.settings.hotkeys.toggleArm = hk.value(QStringLiteral("toggle_arm")).toString(QStringLiteral("F1"));
        m_config.settings.hotkeys.nextPreset = hk.value(QStringLiteral("next_preset")).toString(QStringLiteral("F7"));
        m_config.settings.hotkeys.prevPreset = hk.value(QStringLiteral("prev_preset")).toString(QStringLiteral("F8"));
        m_config.settings.hotkeys.cycleScope = hk.value(QStringLiteral("cycle_scope")).toString(QStringLiteral("F9"));
        m_config.settings.hotkeys.downDec = hk.value(QStringLiteral("down_dec")).toString(QStringLiteral("-"));
        m_config.settings.hotkeys.downInc = hk.value(QStringLiteral("down_inc")).toString(QStringLiteral("="));

        const QJsonObject po = root.value(QStringLiteral("presets")).toObject();
        for (auto it = po.begin(); it != po.end(); ++it) {
            if (it.value().isObject()) {
                RecoilPreset loaded = presetFromJson(it.key(), it.value().toObject());
                // LMB/RMB are primary fire/aim buttons — never let them hijack preset switching
                if (loaded.hotkey.compare(QStringLiteral("LMB"), Qt::CaseInsensitive) == 0
                    || loaded.hotkey.compare(QStringLiteral("RMB"), Qt::CaseInsensitive) == 0) {
                    loaded.hotkey.clear();
                }
                m_config.presets.insert(it.key(), loaded);
            }
        }
        const QJsonObject links = root.value(QStringLiteral("keymap_links")).toObject();
        for (auto it = links.begin(); it != links.end(); ++it) {
            if (it.value().isString() && !it.value().toString().isEmpty()) {
                m_config.keymapLinks.insert(it.key(), it.value().toString());
            }
        }
    } else {
        // Legacy v1 flat dict
        m_config.presets = defaultPresets();
        for (auto it = root.begin(); it != root.end(); ++it) {
            if (it.value().isObject()) {
                m_config.presets.insert(it.key(), presetFromJson(it.key(), it.value().toObject()));
            }
        }
    }

    if (!m_config.presets.contains(QStringLiteral("default"))) {
        m_config.presets.insert(QStringLiteral("default"), defaultPresets().value(QStringLiteral("default")));
    }
    if (!m_config.presets.contains(m_config.settings.activePreset)) {
        m_config.settings.activePreset = QStringLiteral("default");
    }
    return true;
}

bool RecoilConfigStore::save() const
{
    QDir().mkpath(m_configDir);

    QJsonObject hk;
    hk.insert(QStringLiteral("enabled"), m_config.settings.hotkeys.enabled);
    hk.insert(QStringLiteral("toggle_arm"), m_config.settings.hotkeys.toggleArm);
    hk.insert(QStringLiteral("next_preset"), m_config.settings.hotkeys.nextPreset);
    hk.insert(QStringLiteral("prev_preset"), m_config.settings.hotkeys.prevPreset);
    hk.insert(QStringLiteral("cycle_scope"), m_config.settings.hotkeys.cycleScope);
    hk.insert(QStringLiteral("down_dec"), m_config.settings.hotkeys.downDec);
    hk.insert(QStringLiteral("down_inc"), m_config.settings.hotkeys.downInc);

    QJsonObject so;
    so.insert(QStringLiteral("theme"), m_config.settings.theme);
    so.insert(QStringLiteral("backend"), m_config.settings.backend);
    so.insert(QStringLiteral("macos_event_mode"), m_config.settings.macosEventMode);
    so.insert(QStringLiteral("global_sens"), std::round(qBound(0.1, m_config.settings.globalSens, 5.0) * 100.0) / 100.0);
    so.insert(QStringLiteral("active_scope"), m_config.settings.activeScope);
    so.insert(QStringLiteral("active_preset"), m_config.settings.activePreset);
    so.insert(QStringLiteral("dry_run"), m_config.settings.dryRun);
    so.insert(QStringLiteral("show_mini_hud"), m_config.settings.showMiniHud);
    so.insert(QStringLiteral("hotkeys"), hk);

    QJsonObject po;
    for (auto it = m_config.presets.constBegin(); it != m_config.presets.constEnd(); ++it) {
        po.insert(it.key(), presetToJson(it.value()));
    }

    QJsonObject links;
    for (auto it = m_config.keymapLinks.constBegin(); it != m_config.keymapLinks.constEnd(); ++it) {
        links.insert(it.key(), it.value());
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("settings"), so);
    root.insert(QStringLiteral("presets"), po);
    if (!links.isEmpty()) {
        root.insert(QStringLiteral("keymap_links"), links);
    }

    QSaveFile sf(m_configFile);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    sf.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return sf.commit();
}

QStringList RecoilConfigStore::orderedPresetNames(const QString &searchQuery,
                                                  const QString &categoryFilter) const
{
    const QString q = searchQuery.trimmed().toLower();
    const QString cat = categoryFilter.trimmed();
    QVector<RecoilPreset> list;
    for (auto it = m_config.presets.constBegin(); it != m_config.presets.constEnd(); ++it) {
        const RecoilPreset &p = it.value();
        if (!cat.isEmpty() && cat != QStringLiteral("All")) {
            if (cat == QStringLiteral("Favorites")) {
                if (!p.favorite) continue;
            } else if (p.category.compare(cat, Qt::CaseInsensitive) != 0) {
                continue;
            }
        }
        if (!q.isEmpty()) {
            const bool match = p.name.toLower().contains(q)
                || p.category.toLower().contains(q)
                || p.description.toLower().contains(q);
            if (!match) continue;
        }
        list.push_back(p);
    }

    std::sort(list.begin(), list.end(), [](const RecoilPreset &a, const RecoilPreset &b) {
        const bool aDef = (a.name == QStringLiteral("default"));
        const bool bDef = (b.name == QStringLiteral("default"));
        if (aDef != bDef) return aDef;
        if (a.favorite != b.favorite) return a.favorite;
        const int cCmp = a.category.compare(b.category, Qt::CaseInsensitive);
        if (cCmp != 0) return cCmp < 0;
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });

    QStringList out;
    for (const RecoilPreset &p : list) {
        out.append(p.name);
    }
    return out;
}

RecoilPreset RecoilConfigStore::getPreset(const QString &name) const
{
    if (m_config.presets.contains(name)) {
        return m_config.presets.value(name);
    }
    if (m_config.presets.contains(QStringLiteral("default"))) {
        return m_config.presets.value(QStringLiteral("default"));
    }
    return RecoilPreset();
}

void RecoilConfigStore::savePreset(const RecoilPreset &preset)
{
    m_config.presets.insert(preset.name, preset);
    save();
}

bool RecoilConfigStore::deletePreset(const QString &name)
{
    if (name == QStringLiteral("default") || !m_config.presets.contains(name)) {
        return false;
    }
    m_config.presets.remove(name);
    if (m_config.settings.activePreset == name) {
        m_config.settings.activePreset = QStringLiteral("default");
    }
    save();
    return true;
}

bool RecoilConfigStore::exportPresetToFile(const RecoilPreset &preset, const QString &filePath) const
{
    QJsonObject wrap;
    wrap.insert(QStringLiteral("name"), preset.name);
    wrap.insert(QStringLiteral("preset"), presetToJson(preset));
    QSaveFile sf(filePath);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    sf.write(QJsonDocument(wrap).toJson(QJsonDocument::Indented));
    return sf.commit();
}

bool RecoilConfigStore::importPresetFromFile(const QString &filePath, QString &importedNameOut)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;
    const QJsonObject root = doc.object();

    if (root.contains(QStringLiteral("name")) && root.value(QStringLiteral("preset")).isObject()) {
        const QString name = root.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) return false;
        savePreset(presetFromJson(name, root.value(QStringLiteral("preset")).toObject()));
        importedNameOut = name;
        return true;
    }

    if (root.value(QStringLiteral("presets")).isObject()) {
        const QJsonObject po = root.value(QStringLiteral("presets")).toObject();
        for (auto it = po.begin(); it != po.end(); ++it) {
            if (it.value().isObject()) {
                m_config.presets.insert(it.key(), presetFromJson(it.key(), it.value().toObject()));
                importedNameOut = it.key();
            }
        }
        save();
        return !importedNameOut.isEmpty();
    }

    const QString fallbackName = QFileInfo(filePath).baseName();
    savePreset(presetFromJson(fallbackName, root));
    importedNameOut = fallbackName;
    return true;
}

} // namespace Recoil
