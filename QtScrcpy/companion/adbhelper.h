#ifndef ADBHELPER_H
#define ADBHELPER_H

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

#include "../util/config.h"

namespace Companion {

inline QString resolveAdbBinary()
{
    QStringList candidates;
    const QString cfgAdb = Config::getInstance().getAdbPath().trimmed();
    if (!cfgAdb.isEmpty()) {
        candidates << cfgAdb;
    }
    const QString envAdb = QString::fromLocal8Bit(qgetenv("QTSCRCPY_ADB_PATH")).trimmed();
    if (!envAdb.isEmpty()) {
        candidates << envAdb;
    }
#ifdef Q_OS_WIN32
    candidates << (QCoreApplication::applicationDirPath() + QStringLiteral("/adb.exe"));
#else
    candidates << (QCoreApplication::applicationDirPath() + QStringLiteral("/adb"));
#endif
#ifdef Q_OS_MACOS
    candidates << (QDir::homePath() + QStringLiteral("/Library/Android/sdk/platform-tools/adb"));
    candidates << QStringLiteral("/opt/homebrew/bin/adb");
    candidates << QStringLiteral("/usr/local/bin/adb");
#endif
    const QString pathAdb = QStandardPaths::findExecutable(QStringLiteral("adb"));
    if (!pathAdb.isEmpty()) {
        candidates << pathAdb;
    }

    for (const QString &p : candidates) {
        QFileInfo fi(p);
        if (fi.isFile() && fi.isExecutable()) {
            return fi.absoluteFilePath();
        }
    }
    return QStringLiteral("adb");
}

} // namespace Companion

#endif // ADBHELPER_H
