#include <QApplication>
#include <QColor>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPalette>
#include <QSettings>
#include <QStandardPaths>
#ifdef Q_OS_LINUX
#include <QIcon>
#endif
#include <QSurfaceFormat>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTranslator>
#include <QDateTime>

#include "config.h"
#include "dialog.h"
#include "i18n.h"
#include "thememanager.h"
#include "mousetap/mousetap.h"
#include "singleinstance.h"

static Dialog *g_mainDlg = Q_NULLPTR;
static QtMessageHandler g_oldMessageHandler = Q_NULLPTR;
void myMessageOutput(QtMsgType type, const QMessageLogContext &context, const QString &msg);

static QtMsgType g_msgType = QtInfoMsg;
QtMsgType covertLogLevel(const QString &logLevel);

static void migrateLegacyQtScrcpyData()
{
    const QString newBase = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#ifdef Q_OS_MACOS
    const QString legacyBase = QDir::homePath() + QStringLiteral("/Library/Application Support/QtScrcpy/QtScrcpy");
#else
    const QString legacyBase = QDir(newBase).absoluteFilePath(QStringLiteral("../../QtScrcpy/QtScrcpy"));
#endif
    if (legacyBase == newBase || !QDir(legacyBase).exists()) {
        return;
    }

    auto copyDirIfMissing = [](const QString &srcDirPath, const QString &dstDirPath, const QStringList &filters) {
        const QDir srcDir(srcDirPath);
        if (!srcDir.exists()) return;
        QDir().mkpath(dstDirPath);
        const QFileInfoList files = srcDir.entryInfoList(filters, QDir::Files);
        for (const QFileInfo &fi : files) {
            const QString dst = QDir(dstDirPath).filePath(fi.fileName());
            if (!QFileInfo::exists(dst)) {
                QFile::copy(fi.absoluteFilePath(), dst);
            }
        }
    };

    copyDirIfMissing(legacyBase + QStringLiteral("/keymap"), newBase + QStringLiteral("/keymap"), {QStringLiteral("*.json")});
    copyDirIfMissing(legacyBase + QStringLiteral("/config"), newBase + QStringLiteral("/config"), {QStringLiteral("*.ini")});
}

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName("xDiego1st");
    QCoreApplication::setApplicationName("QtScrcpyPlus");
    migrateLegacyQtScrcpyData();

    const QString executableDir = QFileInfo(QString::fromLocal8Bit(argv[0])).absolutePath();
#ifdef Q_OS_MACOS
    const QString repositoryRoot = QDir(executableDir).absoluteFilePath("../../../../../../");
#else
    const QString repositoryRoot = QDir(executableDir).absoluteFilePath("../../..");
#endif
    const QDir repositoryDir(repositoryRoot);
#ifdef Q_OS_MACOS
    const QString bundleResourcesDir = QDir(executableDir).absoluteFilePath("../Resources");
    const QString defaultKeymapPath = QDir(bundleResourcesDir).exists("keymap")
        ? QDir(bundleResourcesDir).filePath("keymap")
        : (repositoryDir.exists("keymap") ? repositoryDir.filePath("keymap") : QDir(executableDir).filePath("keymap"));
    const QString defaultConfigPath = QFileInfo(QDir(bundleResourcesDir).filePath("config/config.ini")).isFile()
        ? QDir(bundleResourcesDir).filePath("config")
        : (QFileInfo(repositoryDir.filePath("config/config.ini")).isFile() ? repositoryDir.filePath("config") : QDir(executableDir).filePath("config"));
#else
    const QString defaultKeymapPath = repositoryDir.exists("keymap")
        ? repositoryDir.filePath("keymap")
        : QDir(executableDir).filePath("keymap");
    const QString defaultConfigPath = QFileInfo(repositoryDir.filePath("config/config.ini")).isFile()
        ? repositoryDir.filePath("config")
        : QDir(executableDir).filePath("config");
#endif

    // Keep packaged defaults separate from mutable user data. Development
    // builds use the repository templates, while release packages use files
    // beside the executable. AppImage AppRun may override these paths.
    if (qgetenv("QTSCRCPY_DEFAULT_KEYMAP_PATH").isEmpty()) {
        qputenv("QTSCRCPY_DEFAULT_KEYMAP_PATH", defaultKeymapPath.toLocal8Bit());
    }
    if (qgetenv("QTSCRCPY_DEFAULT_CONFIG_PATH").isEmpty()) {
        qputenv("QTSCRCPY_DEFAULT_CONFIG_PATH", defaultConfigPath.toLocal8Bit());
    }

    // set env
#ifdef Q_OS_WIN32
    qputenv("QTSCRCPY_ADB_PATH", "../../../QtScrcpy/QtScrcpyCore/src/third_party/adb/win/adb.exe");
    qputenv("QTSCRCPY_SERVER_PATH", "../../../QtScrcpy/QtScrcpyCore/src/third_party/scrcpy-server");
#endif

#ifdef Q_OS_MACOS
    qputenv("QTSCRCPY_ADB_PATH", "../../../../../../QtScrcpy/QtScrcpyCore/src/third_party/adb/mac/adb");
    qputenv("QTSCRCPY_SERVER_PATH", "../../../../../../QtScrcpy/QtScrcpyCore/src/third_party/scrcpy-server");
#endif

#ifdef Q_OS_LINUX
    // Only set environment variables if they are not already set (e.g., by AppImage AppRun)
    if (qgetenv("QTSCRCPY_ADB_PATH").isEmpty()) {
        qputenv("QTSCRCPY_ADB_PATH", "../../../QtScrcpy/QtScrcpyCore/src/third_party/adb/linux/adb");
    }
    if (qgetenv("QTSCRCPY_SERVER_PATH").isEmpty()) {
        qputenv("QTSCRCPY_SERVER_PATH", "../../../QtScrcpy/QtScrcpyCore/src/third_party/scrcpy-server");
    }
#endif

    g_msgType = covertLogLevel(Config::getInstance().getLogLevel());

    // set on QApplication before
    // bug: config path is error on mac
    int opengl = Config::getInstance().getDesktopOpenGL();
    if (0 == opengl) {
        QApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);
    } else if (1 == opengl) {
        QApplication::setAttribute(Qt::AA_UseOpenGLES);
    } else if (2 == opengl) {
        QApplication::setAttribute(Qt::AA_UseDesktopOpenGL);
    }

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);

#if (QT_VERSION >= QT_VERSION_CHECK(5,14,0))
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif
#endif

    QSurfaceFormat varFormat = QSurfaceFormat::defaultFormat();
    varFormat.setVersion(2, 0);
    varFormat.setProfile(QSurfaceFormat::NoProfile);
    /*
    varFormat.setSamples(4);
    varFormat.setAlphaBufferSize(8);
    varFormat.setBlueBufferSize(8);
    varFormat.setRedBufferSize(8);
    varFormat.setGreenBufferSize(8);
    varFormat.setDepthBufferSize(24);
    */
    QSurfaceFormat::setDefaultFormat(varFormat);

    g_oldMessageHandler = qInstallMessageHandler(myMessageOutput);
    QApplication a(argc, argv);

    // Headless/CLI documentation screenshot export (bypasses SingleInstance & never alters user config)
    {
        const QStringList cliArgs = a.arguments();
        const int exportIdx = cliArgs.indexOf(QStringLiteral("--export-screenshots"));
        if (exportIdx >= 0 && exportIdx + 1 < cliArgs.size()) {
            const QStringList vList = QCoreApplication::applicationVersion().split(".");
            if (vList.size() >= 3) {
                a.setApplicationVersion(vList[0] + "." + vList[1] + "." + vList[2]);
            }
            AppI18n::instance().applyLanguage(Config::getInstance().getLanguage(), false);
            ThemeManager::applyTheme(0);
            Dialog exportDlg;
            const bool exported = exportDlg.exportDocumentationScreenshots(cliArgs.at(exportIdx + 1));
            return exported ? 0 : 1;
        }
    }

    // Only one QtScrcpy Plus instance per user. If one is already running (possibly hidden in
    // the system tray), ask it to show its window and exit.
    SingleInstance singleInstance(QStringLiteral("QtScrcpyPlus"));
    if (!singleInstance.isPrimary()) {
        singleInstance.notifyPrimary();
        return 0;
    }

    // Set application icon for Linux (taskbar icon)
#ifdef Q_OS_LINUX
    // Load icon from Qt resource (logo.png is included in res.qrc)
    QIcon appIcon(":/image/tray/logo.png");
    if (!appIcon.isNull()) {
        a.setWindowIcon(appIcon);
    }
#endif

    // windows下通过qmake VERSION变量或者rc设置版本号和应用名称后，这里可以直接拿到
    // mac下拿到的是CFBundleVersion的值
    qDebug() << a.applicationVersion();
    qDebug() << a.applicationName();

    //update version
    QStringList versionList = QCoreApplication::applicationVersion().split(".");
    if (versionList.size() >= 3) {
        QString version = versionList[0] + "." + versionList[1] + "." + versionList[2];
        a.setApplicationVersion(version);
    }

    // One-time migration for v1.4.0: switch existing configs to Bahasa Indonesia (id_ID) default
    {
        QSettings uiSettings(QStringLiteral("xDiego1st"), QStringLiteral("QtScrcpyPlusUI"));
        if (!uiSettings.value(QStringLiteral("migratedDefaultLangIdV140"), false).toBool()) {
            Config::getInstance().updateCommonConfig({{QStringLiteral("Language"), QStringLiteral("id_ID")}});
            uiSettings.setValue(QStringLiteral("migratedDefaultLangIdV140"), true);
        }
    }
    AppI18n::instance().applyLanguage(Config::getInstance().getLanguage(), false);
#if defined(Q_OS_WIN32) || defined(Q_OS_MACOS)
    MouseTap::getInstance()->initMouseEventTap();
#endif

    // Load selected modern theme (persisted in QSettings)
    ThemeManager::applyTheme(ThemeManager::savedThemeIndex());

    qsc::AdbProcess::setAdbPath(Config::getInstance().getAdbPath());

    g_mainDlg = new Dialog {};
    g_mainDlg->show();
    QObject::connect(&singleInstance, &SingleInstance::activateRequested, g_mainDlg, &Dialog::bringToFront);

    qInfo() << QStringLiteral("QtScrcpy Plus v%1 • by xDiego1st <https://github.com/xDiego1st/QtScrcpy-Plus>")
                   .arg(QCoreApplication::applicationVersion());
    qInfo() << QStringLiteral("All-in-One Low-Latency Android Gaming Mirror, Native Mouse Macro Studio & Companion HUD.");
    qInfo() << QStringLiteral("Built upon open-source QtScrcpy & scrcpy (Apache-2.0).");

    int ret = a.exec();
    delete g_mainDlg;

#if defined(Q_OS_WIN32) || defined(Q_OS_MACOS)
    MouseTap::getInstance()->quitMouseEventTap();
#endif
    return ret;
}

QtMsgType covertLogLevel(const QString &logLevel)
{
    if ("debug" == logLevel) {
        return QtDebugMsg;
    }

    if ("info" == logLevel) {
        return QtInfoMsg;
    }

    if ("warn" == logLevel) {
        return QtWarningMsg;
    }

    if ("error" == logLevel) {
        return QtCriticalMsg;
    }

#ifdef QT_NO_DEBUG
    return QtInfoMsg;
#else
    return QtDebugMsg;
#endif
}

void myMessageOutput(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    QString outputMsg;
    
#ifdef ENABLE_DETAILED_LOGS
    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    
    if (context.file && context.line > 0) {
        QString fileName = QString::fromUtf8(context.file);

        int lastSlash = fileName.lastIndexOf('/');
        if (lastSlash >= 0) {
            fileName = fileName.mid(lastSlash + 1);
        }
        lastSlash = fileName.lastIndexOf('\\');
        if (lastSlash >= 0) {
            fileName = fileName.mid(lastSlash + 1);
        }
        
        outputMsg = QString("[ %1 %2: %3 ] %4").arg(timestamp).arg(fileName).arg(context.line).arg(msg);
    } else {
        outputMsg = QString("[%1] %2").arg(timestamp).arg(msg);
    }

    switch (type) {
    case QtDebugMsg:
        outputMsg.prepend("[debug] ");
        break;
    case QtInfoMsg:
        outputMsg.prepend("[info] ");
        break;
    case QtWarningMsg:
        outputMsg.prepend("[warring] ");
        break;
    case QtCriticalMsg:
        outputMsg.prepend("[critical] ");
        break;
    case QtFatalMsg:
        outputMsg.prepend("[fatal] ");
        break;
    }

    fprintf(stderr, "%s\n", outputMsg.toUtf8().constData());
#else
    outputMsg = msg;
    if (g_oldMessageHandler) {
        g_oldMessageHandler(type, context, outputMsg);
    }
#endif

    // Is Qt log level higher than warning?
    float fLogLevel = g_msgType;
    if (QtInfoMsg == g_msgType) {
        fLogLevel = QtDebugMsg + 0.5f;
    }
    float fLogLevel2 = type;
    if (QtInfoMsg == type) {
        fLogLevel2 = QtDebugMsg + 0.5f;
    }

    if (fLogLevel <= fLogLevel2) {
        if (g_mainDlg && g_mainDlg->isVisible() && !g_mainDlg->filterLog(outputMsg)) {
            g_mainDlg->outLog(outputMsg);
        }
    }

    if (QtFatalMsg == type) {
        //abort();
    }
}
