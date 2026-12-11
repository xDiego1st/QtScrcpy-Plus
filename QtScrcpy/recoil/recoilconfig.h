#ifndef RECOILCONFIG_H
#define RECOILCONFIG_H

#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include "recoilmodels.h"

namespace Recoil {

class RecoilConfigStore
{
public:
    RecoilConfigStore();

    QString configFilePath() const;
    RecoilAppConfig &config() { return m_config; }
    const RecoilAppConfig &config() const { return m_config; }

    bool load();
    bool save() const;

    QStringList orderedPresetNames(const QString &searchQuery = QString(),
                                   const QString &categoryFilter = QString()) const;
    RecoilPreset getPreset(const QString &name) const;
    void savePreset(const RecoilPreset &preset);
    bool deletePreset(const QString &name);

    bool exportPresetToFile(const RecoilPreset &preset, const QString &filePath) const;
    bool importPresetFromFile(const QString &filePath, QString &importedNameOut);

    static QMap<QString, RecoilPreset> defaultPresets();
    static QMap<QString, QVector<SprayStage>> stageTemplates();

private:
    static RecoilPreset presetFromJson(const QString &name, const QJsonObject &obj);
    static QJsonObject presetToJson(const RecoilPreset &preset);

    QString m_configDir;
    QString m_configFile;
    RecoilAppConfig m_config;
};

} // namespace Recoil

#endif // RECOILCONFIG_H
