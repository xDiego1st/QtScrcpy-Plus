#ifndef COMPANIONINSTALLER_H
#define COMPANIONINSTALLER_H

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QSet>
#include <QString>

namespace Companion {

class CompanionInstaller : public QObject
{
    Q_OBJECT
public:
    static constexpr const char *kCompanionPackage = "com.qtscrcpy.plus.companion";
    static constexpr const char *kLegacyPackage = "com.qtscrcpy.keymapoverlay";
    static constexpr int kBundledVersionCode = 110;
    static constexpr const char *kBundledVersionName = "1.1.0";
    static constexpr const char *kGithubLatestReleaseApi =
        "https://api.github.com/repos/xDiego1st/QtScrcpy-Plus/releases/latest";

    explicit CompanionInstaller(QObject *parent = nullptr);
    ~CompanionInstaller() override;

    QString findBundledApkPath() const;
    QString cachedOtaApkPath() const;
    bool isBusy() const { return m_busy; }

    void checkDeviceCompanion(const QString &serial, bool autoInstallIfMissing);
    void installOrUpdateCompanion(const QString &serial, bool preferGithubOta = true);
    void uninstallLegacyOverlay(const QString &serial);
    void launchCompanionService(const QString &serial);
    void openCompanionActivity(const QString &serial);
    void checkLatestGithubRelease();

signals:
    void statusLog(const QString &msg);
    void companionStatusUpdated(const QString &serial, bool installed,
                                const QString &versionName, int versionCode,
                                bool legacyDetected);
    void progressChanged(int percent, const QString &stageText);
    void installFinished(const QString &serial, bool success, const QString &message);
    void releaseCheckFinished(bool ok, const QString &latestTag, const QString &releaseUrl, const QString &apkUrl);

private:
    void downloadLatestApkThenInstall(const QString &serial);
    void downloadApkFromUrl(const QString &serial, const QString &url, const QString &tag);
    void runAdbInstallPipeline(const QString &serial, const QString &apkPath, const QString &sourceLabel);
    void grantOverlayPermissionAndStart(const QString &serial, const QString &sourceLabel);
    void checkLegacyPackage(const QString &serial, bool installed, const QString &verName, int verCode, bool autoInstallIfMissing);

    QNetworkAccessManager m_net;
    bool m_busy = false;
    QSet<QString> m_autoAttemptedSerials;
};

} // namespace Companion

#endif // COMPANIONINSTALLER_H
