#include "companioninstaller.h"
#include "adbhelper.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

namespace Companion {

CompanionInstaller::CompanionInstaller(QObject *parent)
    : QObject(parent)
{
}

CompanionInstaller::~CompanionInstaller() = default;

QString CompanionInstaller::findBundledApkPath() const
{
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates;
#ifdef Q_OS_MACOS
    candidates << QDir(appDir).absoluteFilePath(QStringLiteral("../Resources/companion/QtScrcpy-Plus-Companion.apk"));
#endif
    candidates << (appDir + QStringLiteral("/companion/QtScrcpy-Plus-Companion.apk"));
    candidates << (appDir + QStringLiteral("/QtScrcpy-Plus-Companion.apk"));
#ifdef Q_OS_MACOS
    const QString repoRoot = QDir(appDir).absoluteFilePath(QStringLiteral("../../../../../../"));
#else
    const QString repoRoot = QDir(appDir).absoluteFilePath(QStringLiteral("../../.."));
#endif
    candidates << QDir(repoRoot).filePath(QStringLiteral("QtScrcpy/companion/QtScrcpy-Plus-Companion.apk"));
    candidates << QDir(repoRoot).filePath(QStringLiteral("android-companion/dist/QtScrcpy-Plus-Companion.apk"));

    for (const QString &p : candidates) {
        QFileInfo fi(p);
        if (fi.isFile() && fi.size() > 10000) {
            return fi.absoluteFilePath();
        }
    }
    return QString();
}

QString CompanionInstaller::cachedOtaApkPath() const
{
    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/companion_cache");
    QDir().mkpath(cacheDir);
    return QDir(cacheDir).filePath(QStringLiteral("QtScrcpy-Plus-Companion.apk"));
}

void CompanionInstaller::checkDeviceCompanion(const QString &serial, bool autoInstallIfMissing)
{
    if (serial.trimmed().isEmpty()) {
        return;
    }

    const QString adb = resolveAdbBinary();
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, serial, autoInstallIfMissing](int exitCode, QProcess::ExitStatus) {
                const QString out = QString::fromUtf8(proc->readAllStandardOutput());
                proc->deleteLater();

                bool installed = false;
                int verCode = 0;
                QString verName;

                if (exitCode == 0 && out.contains(QStringLiteral("Package [com.qtscrcpy.plus.companion]"))) {
                    installed = true;
                    static const QRegularExpression reCode(QStringLiteral("versionCode=(\\d+)"));
                    static const QRegularExpression reName(QStringLiteral("versionName=([^\\s]+)"));
                    const auto mc = reCode.match(out);
                    if (mc.hasMatch()) verCode = mc.captured(1).toInt();
                    const auto mn = reName.match(out);
                    if (mn.hasMatch()) verName = mn.captured(1);
                }

                checkLegacyPackage(serial, installed, verName, verCode, autoInstallIfMissing);
            });

    proc->start(adb, {QStringLiteral("-s"), serial, QStringLiteral("shell"),
                      QStringLiteral("dumpsys"), QStringLiteral("package"),
                      QString::fromLatin1(kCompanionPackage)});
}

void CompanionInstaller::checkLegacyPackage(const QString &serial, bool installed,
                                            const QString &verName, int verCode,
                                            bool autoInstallIfMissing)
{
    const QString adb = resolveAdbBinary();
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, serial, installed, verName, verCode, autoInstallIfMissing](int, QProcess::ExitStatus) {
                const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
                proc->deleteLater();

                const bool legacyDetected = out.contains(QStringLiteral("package:"));
                emit companionStatusUpdated(serial, installed, verName, verCode, legacyDetected);

                if (installed && (!autoInstallIfMissing || verCode >= kBundledVersionCode)) {
                    launchCompanionService(serial);
                    return;
                }

                if (autoInstallIfMissing && !m_busy && !m_autoAttemptedSerials.contains(serial)) {
                    m_autoAttemptedSerials.insert(serial);
                    emit statusLog(QStringLiteral("[Companion] Aplikasi Android belum terpasang/lawas di %1 — memulai auto-download & auto-install...").arg(serial));
                    installOrUpdateCompanion(serial, true);
                }
            });

    proc->start(adb, {QStringLiteral("-s"), serial, QStringLiteral("shell"),
                      QStringLiteral("pm"), QStringLiteral("path"),
                      QString::fromLatin1(kLegacyPackage)});
}

void CompanionInstaller::installOrUpdateCompanion(const QString &serial, bool preferGithubOta)
{
    if (serial.trimmed().isEmpty()) {
        emit statusLog(QStringLiteral("[Companion] Tidak ada perangkat ADB yang dipilih."));
        return;
    }
    if (m_busy) {
        emit statusLog(QStringLiteral("[Companion] Proses unduh/instalasi masih berjalan..."));
        return;
    }
    m_busy = true;

    if (preferGithubOta) {
        downloadLatestApkThenInstall(serial);
    } else {
        const QString bundled = findBundledApkPath();
        if (!bundled.isEmpty()) {
            runAdbInstallPipeline(serial, bundled, QStringLiteral("Bundled APK v1.0.0"));
        } else {
            downloadLatestApkThenInstall(serial);
        }
    }
}

void CompanionInstaller::downloadLatestApkThenInstall(const QString &serial)
{
    emit progressChanged(8, QStringLiteral("Memeriksa GitHub Releases (xDiego1st/QtScrcpy-Plus)..."));

    QNetworkRequest req(QUrl(QString::fromLatin1(kGithubLatestReleaseApi)));
    req.setRawHeader("User-Agent", "QtScrcpy-Plus/1.2.0");
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(4500);

    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, serial]() {
        const auto err = reply->error();
        const QByteArray body = reply->readAll();
        reply->deleteLater();

        if (err == QNetworkReply::NoError) {
            const QJsonDocument doc = QJsonDocument::fromJson(body);
            if (doc.isObject()) {
                const QJsonObject root = doc.object();
                const QString tag = root.value(QStringLiteral("tag_name")).toString(QStringLiteral("latest"));
                const QJsonArray assets = root.value(QStringLiteral("assets")).toArray();
                QString bestUrl;
                for (const QJsonValue &val : assets) {
                    const QJsonObject a = val.toObject();
                    const QString name = a.value(QStringLiteral("name")).toString();
                    const QString dl = a.value(QStringLiteral("browser_download_url")).toString();
                    if (name.compare(QStringLiteral("QtScrcpy-Plus-Companion.apk"), Qt::CaseInsensitive) == 0) {
                        bestUrl = dl;
                        break;
                    }
                    if (bestUrl.isEmpty() && name.endsWith(QStringLiteral(".apk"), Qt::CaseInsensitive)) {
                        bestUrl = dl;
                    }
                }
                if (!bestUrl.isEmpty()) {
                    downloadApkFromUrl(serial, bestUrl, tag);
                    return;
                }
            }
        }

        // Seamless offline / pre-release fallback to bundled APK inside the app
        const QString bundled = findBundledApkPath();
        if (!bundled.isEmpty()) {
            emit statusLog(QStringLiteral("[Companion] Menggunakan APK bawaan offline (QtScrcpy-Plus-Companion.apk)."));
            runAdbInstallPipeline(serial, bundled, QStringLiteral("Bundled APK v1.0.0"));
            return;
        }

        m_busy = false;
        emit progressChanged(0, QStringLiteral("Gagal menemukan APK Companion"));
        emit installFinished(serial, false, QStringLiteral("Tidak dapat mengunduh APK dari GitHub dan APK bawaan tidak ditemukan."));
    });
}

void CompanionInstaller::downloadApkFromUrl(const QString &serial, const QString &url, const QString &tag)
{
    emit statusLog(QStringLiteral("[Companion] Mengunduh QtScrcpy Plus Companion (%1) dari GitHub...").arg(tag));
    emit progressChanged(15, QStringLiteral("Mengunduh Companion APK (%1)...").arg(tag));

    QNetworkRequest req{QUrl(url)};
    req.setRawHeader("User-Agent", "QtScrcpy-Plus/1.2.0");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(20000);

    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::downloadProgress, this, [this, tag](qint64 recvd, qint64 total) {
        if (total > 0) {
            const int pct = 15 + static_cast<int>((recvd * 55) / total);
            emit progressChanged(qBound(15, pct, 70), QStringLiteral("Mengunduh APK %1 (%2%)...").arg(tag).arg((recvd * 100) / total));
        }
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, serial, tag]() {
        const auto err = reply->error();
        const QByteArray bytes = reply->readAll();
        reply->deleteLater();

        if (err == QNetworkReply::NoError && bytes.size() > 15000 && bytes.startsWith("PK")) {
            const QString outPath = cachedOtaApkPath();
            QFile f(outPath);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                f.write(bytes);
                f.close();
                runAdbInstallPipeline(serial, outPath, QStringLiteral("GitHub Release %1").arg(tag));
                return;
            }
        }

        const QString bundled = findBundledApkPath();
        if (!bundled.isEmpty()) {
            emit statusLog(QStringLiteral("[Companion] Unduhan OTA gagal — beralih otomatis ke APK bawaan."));
            runAdbInstallPipeline(serial, bundled, QStringLiteral("Bundled APK v1.0.0"));
            return;
        }

        m_busy = false;
        emit progressChanged(0, QStringLiteral("Unduhan APK gagal"));
        emit installFinished(serial, false, QStringLiteral("Gagal mengunduh APK dari GitHub Releases."));
    });
}

void CompanionInstaller::runAdbInstallPipeline(const QString &serial, const QString &apkPath, const QString &sourceLabel)
{
    emit progressChanged(75, QStringLiteral("Menginstal APK ke perangkat via ADB..."));
    emit statusLog(QStringLiteral("[Companion] Menjalankan adb install -r -g (%1)...").arg(sourceLabel));

    const QString adb = resolveAdbBinary();
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, serial, sourceLabel](int exitCode, QProcess::ExitStatus) {
                const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
                const QString err = QString::fromUtf8(proc->readAllStandardError()).trimmed();
                proc->deleteLater();

                if (exitCode == 0 && (out.contains(QStringLiteral("Success")) || err.isEmpty())) {
                    emit statusLog(QStringLiteral("[Companion] APK berhasil terpasang! Mengaktifkan izin overlay otomatis..."));
                    grantOverlayPermissionAndStart(serial, sourceLabel);
                } else {
                    m_busy = false;
                    emit progressChanged(0, QStringLiteral("Instalasi ADB gagal"));
                    const QString reason = err.isEmpty() ? out : err;
                    emit statusLog(QStringLiteral("[Companion] adb install gagal: %1").arg(reason));
                    emit installFinished(serial, false, reason);
                }
            });

    proc->start(adb, {QStringLiteral("-s"), serial, QStringLiteral("install"),
                      QStringLiteral("-r"), QStringLiteral("-g"), apkPath});
}

void CompanionInstaller::grantOverlayPermissionAndStart(const QString &serial, const QString &sourceLabel)
{
    emit progressChanged(90, QStringLiteral("Mengaktifkan izin SYSTEM_ALERT_WINDOW & menjalankan HUD..."));

    const QString adb = resolveAdbBinary();
    auto *appopsProc = new QProcess(this);
    connect(appopsProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, appopsProc, serial, sourceLabel](int, QProcess::ExitStatus) {
                appopsProc->deleteLater();
                launchCompanionService(serial);
                m_busy = false;
                emit progressChanged(100, QStringLiteral("QtScrcpy Plus Companion siap (%1) ✓").arg(sourceLabel));
                emit statusLog(QStringLiteral("[Companion] Izin overlay diaktifkan & Companion HUD dijalankan otomatis!"));
                emit installFinished(serial, true, sourceLabel);
                QTimer::singleShot(800, this, [this, serial]() {
                    checkDeviceCompanion(serial, false);
                });
            });

    appopsProc->start(adb, {QStringLiteral("-s"), serial, QStringLiteral("shell"),
                            QStringLiteral("appops"), QStringLiteral("set"),
                            QString::fromLatin1(kCompanionPackage),
                            QStringLiteral("SYSTEM_ALERT_WINDOW"), QStringLiteral("allow")});
}

void CompanionInstaller::launchCompanionService(const QString &serial)
{
    if (serial.trimmed().isEmpty()) return;
    const QString adb = resolveAdbBinary();
    QProcess::startDetached(adb, {QStringLiteral("-s"), serial, QStringLiteral("shell"),
                                  QStringLiteral("am"), QStringLiteral("start-foreground-service"),
                                  QStringLiteral("-n"),
                                  QStringLiteral("com.qtscrcpy.plus.companion/.OverlayService"),
                                  QStringLiteral("-a"),
                                  QStringLiteral("com.qtscrcpy.plus.companion.START")});
}

void CompanionInstaller::openCompanionActivity(const QString &serial)
{
    if (serial.trimmed().isEmpty()) return;
    const QString adb = resolveAdbBinary();
    QProcess::startDetached(adb, {QStringLiteral("-s"), serial, QStringLiteral("shell"),
                                  QStringLiteral("am"), QStringLiteral("start"),
                                  QStringLiteral("-n"),
                                  QStringLiteral("com.qtscrcpy.plus.companion/.MainActivity")});
}

void CompanionInstaller::uninstallLegacyOverlay(const QString &serial)
{
    if (serial.trimmed().isEmpty()) return;
    const QString adb = resolveAdbBinary();
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, serial](int exitCode, QProcess::ExitStatus) {
                proc->deleteLater();
                emit statusLog(exitCode == 0
                    ? QStringLiteral("[Companion] Overlay versi lama (com.qtscrcpy.keymapoverlay) berhasil dihapus.")
                    : QStringLiteral("[Companion] Gagal menghapus overlay versi lama."));
                checkDeviceCompanion(serial, false);
            });
    proc->start(adb, {QStringLiteral("-s"), serial, QStringLiteral("uninstall"),
                      QString::fromLatin1(kLegacyPackage)});
}

void CompanionInstaller::checkLatestGithubRelease()
{
    QNetworkRequest req(QUrl(QString::fromLatin1(kGithubLatestReleaseApi)));
    req.setRawHeader("User-Agent", "QtScrcpy-Plus/1.2.0");
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(6000);

    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        const auto err = reply->error();
        const QByteArray body = reply->readAll();
        reply->deleteLater();

        if (err != QNetworkReply::NoError) {
            emit releaseCheckFinished(false, QString(), QString(), QString());
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(body);
        if (!doc.isObject()) {
            emit releaseCheckFinished(false, QString(), QString(), QString());
            return;
        }
        const QJsonObject root = doc.object();
        const QString tag = root.value(QStringLiteral("tag_name")).toString();
        const QString htmlUrl = root.value(QStringLiteral("html_url")).toString();
        QString apkUrl;
        for (const QJsonValue &v : root.value(QStringLiteral("assets")).toArray()) {
            const QJsonObject a = v.toObject();
            if (a.value(QStringLiteral("name")).toString().endsWith(QStringLiteral(".apk"), Qt::CaseInsensitive)) {
                apkUrl = a.value(QStringLiteral("browser_download_url")).toString();
                break;
            }
        }
        emit releaseCheckFinished(true, tag, htmlUrl, apkUrl);
    });
}

} // namespace Companion
