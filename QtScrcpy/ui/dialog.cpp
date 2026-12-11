#include <memory>
#include <QDebug>
#include <QAbstractItemView>
#include <QDesktopServices>
#include <QDialog>
#include <QCheckBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QPixmap>
#include <QStyle>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QSizePolicy>
#include <QScreen>
#include <QScrollArea>
#include <QSet>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QSpinBox>
#include <QHeaderView>
#include <QTableWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QTcpSocket>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>
#include <QUrl>

#include "config.h"
#include "dialog.h"
#include "keymapradarwidget.h"
#include "thememanager.h"
#include "ui_dialog.h"
#include "videoform.h"
#include "../groupcontroller/groupcontroller.h"
#include "../recoil/recoilengine.h"
#include "../recoil/recoilstudiowidget.h"
#include "../recoil/universalkey.h"
#ifdef Q_OS_MACOS
#include "../recoil/macosrecoilbackend.h"
#endif
#include "../companion/adbhelper.h"
#include "../companion/companioninstaller.h"
#include "../companion/overlaysyncbridge.h"

#ifdef Q_OS_WIN32
#include "../util/winutils.h"
#endif

QString s_keyMapPath = "";
QString s_defaultKeyMapPath = "";

namespace {
class ComboBoxItemDelegate final : public QStyledItemDelegate
{
public:
    explicit ComboBoxItemDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize hint = QStyledItemDelegate::sizeHint(option, index);
        hint.setHeight(qMax(hint.height(), 30));
        return hint;
    }
};
} // namespace

const QString &getKeyMapPath()
{
    if (s_keyMapPath.isEmpty()) {
        s_keyMapPath = QString::fromLocal8Bit(qgetenv("QTSCRCPY_KEYMAP_PATH"));
        if (s_keyMapPath.isEmpty()) {
            s_keyMapPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/keymap";
        }
        if (!QDir().mkpath(s_keyMapPath)) {
            qWarning() << "Failed to create keymap directory:" << s_keyMapPath;
        }
    }
    return s_keyMapPath;
}

const QString &getDefaultKeyMapPath()
{
    if (s_defaultKeyMapPath.isEmpty()) {
        s_defaultKeyMapPath = QString::fromLocal8Bit(qgetenv("QTSCRCPY_DEFAULT_KEYMAP_PATH"));
        if (s_defaultKeyMapPath.isEmpty()) {
            s_defaultKeyMapPath = QCoreApplication::applicationDirPath() + "/keymap";
        }
    }
    return s_defaultKeyMapPath;
}

void initializeKeyMapDirectory()
{
    const QDir defaultDir(getDefaultKeyMapPath());
    const QDir userDir(getKeyMapPath());
    if (!defaultDir.exists() || !userDir.exists()) {
        return;
    }

    // Only seed default templates when the user keymap directory has ZERO *.json files,
    // so deleted/unused templates are never forced back over the user's own config.
    const QFileInfoList existing = userDir.entryInfoList(QStringList() << "*.json", QDir::Files);
    if (!existing.isEmpty()) {
        return;
    }

    const QFileInfoList defaults = defaultDir.entryInfoList(QStringList() << "*.json", QDir::Files);
    for (const QFileInfo &fileInfo : defaults) {
        const QString userFile = userDir.filePath(fileInfo.fileName());
        if (!QFileInfo::exists(userFile) && !QFile::copy(fileInfo.filePath(), userFile)) {
            qWarning() << "Failed to copy default keymap to:" << userFile;
        }
    }
}

Dialog::Dialog(QWidget *parent) : QWidget(parent), ui(new Ui::Widget)
{
    ui->setupUi(this);
    initializeKeyMapDirectory();
    initUI();

    updateBootConfig(true);

    // Intel Mac 上如果配置文件遗留 decodeMode=1，强制重置为 0
    // （VideoToolbox 选项在 initUI() 中已被移除）
#if defined(Q_OS_MACOS) && !defined(__arm64__)
    if (ui->decodeModeBox->currentIndex() != 0) {
        ui->decodeModeBox->setCurrentIndex(0);
    }
#endif

    on_useSingleModeCheck_clicked();
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        const QRect availableGeometry = screen->availableGeometry();
        move(availableGeometry.x() + (availableGeometry.width() - width()) / 2,
             availableGeometry.y() + (availableGeometry.height() - height()) / 2);
    }
    on_updateDevice_clicked();

    connect(&m_autoUpdatetimer, &QTimer::timeout, this, &Dialog::on_updateDevice_clicked);
    if (ui->autoUpdatecheckBox->isChecked()) {
        m_autoUpdatetimer.start(5000);
    }

    connect(&m_adb, &qsc::AdbProcess::adbProcessResult, this, [this](qsc::AdbProcess::ADB_EXEC_RESULT processResult) {
        QString log = "";
        bool newLine = true;
        QStringList args = m_adb.arguments();

        switch (processResult) {
        case qsc::AdbProcess::AER_ERROR_START:
            break;
        case qsc::AdbProcess::AER_SUCCESS_START:
            log = "adb run";
            newLine = false;
            break;
        case qsc::AdbProcess::AER_ERROR_EXEC:
            //log = m_adb.getErrorOut();
            if (args.contains("ifconfig") && args.contains("wlan0")) {
                getIPbyIp();
            }
            break;
        case qsc::AdbProcess::AER_ERROR_MISSING_BINARY:
            log = "adb not found";
            break;
        case qsc::AdbProcess::AER_SUCCESS_EXEC:
            //log = m_adb.getStdOut();
            if (args.contains("devices")) {
                QStringList devices = m_adb.getDevicesSerialFromStdOut();
                ui->serialBox->clear();
                ui->connectedPhoneList->clear();
                for (auto &item : devices) {
                    ui->serialBox->addItem(item);
                    ui->connectedPhoneList->addItem(Config::getInstance().getNickName(item) + "-" + item);
                }
            } else if (args.contains("show") && args.contains("wlan0")) {
                QString ip = m_adb.getDeviceIPFromStdOut();
                if (ip.isEmpty()) {
                    log = "ip not find, connect to wifi?";
                    break;
                }
                ui->deviceIpEdt->setEditText(ip);
            } else if (args.contains("ifconfig") && args.contains("wlan0")) {
                QString ip = m_adb.getDeviceIPFromStdOut();
                if (ip.isEmpty()) {
                    log = "ip not find, connect to wifi?";
                    break;
                }
                ui->deviceIpEdt->setEditText(ip);
            } else if (args.contains("ip -o a")) {
                QString ip = m_adb.getDeviceIPByIpFromStdOut();
                if (ip.isEmpty()) {
                    log = "ip not find, connect to wifi?";
                    break;
                }
                ui->deviceIpEdt->setEditText(ip);
            }
            break;
        }
        if (!log.isEmpty()) {
            outLog(log, newLine);
        }
    });

    m_hideIcon = new QSystemTrayIcon(this);
    m_hideIcon->setIcon(QIcon(":/image/tray/logo.png"));
    m_menu = new QMenu(this);
    QAction *trayMacroOpen = m_menu->addAction(QStringLiteral("⚡ Buka Mouse Macro"));
    connect(trayMacroOpen, &QAction::triggered, this, [this]() { openNrtuiStudio(false); });
    QAction *trayMacroPop = m_menu->addAction(QStringLiteral("⧉ Pop-Out Jendela Mouse Macro"));
    connect(trayMacroPop, &QAction::triggered, this, [this]() { openNrtuiStudio(true); });
    QAction *trayMacroArm = m_menu->addAction(QStringLiteral("⚡ Arm / Disarm Mouse Macro (F1)"));
    connect(trayMacroArm, &QAction::triggered, this, []() { Recoil::RecoilEngine::instance().toggleArmed(); });
    m_menu->addSeparator();
    m_quit = new QAction(this);
    m_showWindow = new QAction(this);
    m_showWindow->setText(tr("show"));
    m_quit->setText(tr("quit"));
    m_menu->addAction(m_showWindow);
    m_menu->addAction(m_quit);
    m_hideIcon->setContextMenu(m_menu);
    m_hideIcon->show();
    connect(m_showWindow, &QAction::triggered, this, &Dialog::bringToFront);
    connect(m_quit, &QAction::triggered, this, [this]() {
        m_hideIcon->hide();
        qApp->quit();
    });
    connect(m_hideIcon, &QSystemTrayIcon::activated, this, &Dialog::slotActivated);

    connect(&qsc::IDeviceManage::getInstance(), &qsc::IDeviceManage::deviceConnected, this, &Dialog::onDeviceConnected);
    connect(&qsc::IDeviceManage::getInstance(), &qsc::IDeviceManage::deviceDisconnected, this, &Dialog::onDeviceDisconnected);

    m_hideIcon->setToolTip(QStringLiteral("QtScrcpy Plus v%1 • by xDiego1st").arg(QCoreApplication::applicationVersion()));
    setupRecoilAndCompanionIntegration();
    setupApplicationMenuBar();
}

Dialog::~Dialog()
{
    stopRemoteKeyCaptureForPhone();
    m_autoUpdatetimer.stop();
    if (m_nrtuiFloatingWindow) {
        QObject::disconnect(m_nrtuiFloatingWindow, nullptr, this, nullptr);
        delete m_nrtuiFloatingWindow.data();
        m_nrtuiFloatingWindow = nullptr;
        m_recoilStudio = nullptr;
    }
    if (m_overlayBridge) {
        m_overlayBridge->blockSignals(true);
        QObject::disconnect(m_overlayBridge, nullptr, this, nullptr);
        m_overlayBridge->stopSession();
    }
    if (m_companionInstaller) {
        m_companionInstaller->blockSignals(true);
        QObject::disconnect(m_companionInstaller, nullptr, this, nullptr);
    }
    QObject::disconnect(&Recoil::RecoilEngine::instance(), nullptr, this, nullptr);
#ifdef Q_OS_MACOS
    Recoil::MacOSRecoilBackend::instance().shutdown();
#endif
    delete m_appMenuBar;
    m_appMenuBar = nullptr;
    m_doctorAdbBadge = nullptr;
    m_doctorCompanionBadge = nullptr;
    m_doctorTunnelBadge = nullptr;
    m_headerRecoilBtn = nullptr;
    m_menuArmAction = nullptr;
    m_configTabs = nullptr;
    m_keymapRadar = nullptr;
    m_keymapNodesTable = nullptr;
    qDebug() << "~Dialog()";
    updateBootConfig(false);
    qsc::IDeviceManage::getInstance().disconnectAllDevice();
    delete ui;
    ui = nullptr;
}

void Dialog::initUI()
{
    setAttribute(Qt::WA_DeleteOnClose);
    //setWindowFlags(windowFlags() | Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint | Qt::CustomizeWindowHint);

    setWindowTitle(Config::getInstance().getTitle());
#ifdef Q_OS_LINUX
    // Set window icon (inherits from application icon set in main.cpp)
    // If application icon was set, this will use it automatically
    if (!qApp->windowIcon().isNull()) {
        setWindowIcon(qApp->windowIcon());
    }
#endif

#ifdef Q_OS_WIN32
    WinUtils::setDarkBorderToWindow((HWND)this->winId(), true);
#endif

    ui->bitRateEdit->setValidator(new QIntValidator(1, 99999, this));

    ui->presetConfigBtn->setVisible(false);

    // Populate the codec-mode combo. Index 0 is the static "Default (Auto)"
    // item from the .ui; every registered encoder preset is appended below it.
    for (const EncoderPreset &preset : EncoderPresetRegistry::all()) {
        ui->codecModeBox->addItem(preset.displayName);
    }

    ui->maxSizeBox->addItem("640");
    ui->maxSizeBox->addItem("720");
    ui->maxSizeBox->addItem("1080");
    ui->maxSizeBox->addItem("1280");
    ui->maxSizeBox->addItem("1920");
    ui->maxSizeBox->addItem(tr("original"));

    ui->videoSourceBox->addItem(tr("display"));
    ui->videoSourceBox->addItem(tr("camera"));
    ui->cameraFacingBox->addItem(tr("back"));
    ui->cameraFacingBox->addItem(tr("front"));

    ui->formatBox->addItem("mp4");
    ui->formatBox->addItem("mkv");

    ui->lockOrientationBox->addItem(tr("no lock"));
    ui->lockOrientationBox->addItem("0");
    ui->lockOrientationBox->addItem("90");
    ui->lockOrientationBox->addItem("180");
    ui->lockOrientationBox->addItem("270");
    ui->lockOrientationBox->setCurrentIndex(0);

    ui->decodeModeBox->addItem(tr("FFmpeg + OpenGL (Universal Default)"));
    ui->decodeModeBox->addItem(tr("VideoToolbox + Metal (Apple Silicon Only)"));
    ui->decodeModeBox->setCurrentIndex(0);

#ifndef Q_OS_MACOS
    // 非 macOS：隐藏整个解码模式控件行
    ui->decodeModeLabel->hide();
    ui->decodeModeBox->hide();
#elif !defined(__arm64__)
    // Intel Mac：移除 VideoToolbox 选项，用户只看到 FFmpeg
    ui->decodeModeBox->removeItem(1);
#endif

    // 加载IP历史记录
    loadIpHistory();

    // 加载端口历史记录
    loadPortHistory();

    // 为deviceIpEdt添加右键菜单
    if (ui->deviceIpEdt->lineEdit()) {
        ui->deviceIpEdt->lineEdit()->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(ui->deviceIpEdt->lineEdit(), &QWidget::customContextMenuRequested,
                this, &Dialog::showIpEditMenu);
    }
    
    // 为devicePortEdt添加右键菜单
    if (ui->devicePortEdt->lineEdit()) {
        ui->devicePortEdt->lineEdit()->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(ui->devicePortEdt->lineEdit(), &QWidget::customContextMenuRequested,
                this, &Dialog::showPortEditMenu);
    }
    initAdvancedDisplayUi();

    m_configTabs = new QTabWidget(ui->rightWidget);
    QTabWidget *configTabs = m_configTabs;
    configTabs->tabBar()->setExpanding(false);
    configTabs->tabBar()->setUsesScrollButtons(false);
    configTabs->tabBar()->setElideMode(Qt::ElideNone);

    // Detach all .ui cards from their original placeholders before assembling our 2-pane Studio layout
    ui->verticalLayout_5->removeWidget(ui->useSingleModeCheck);
    ui->verticalLayout_5->removeWidget(ui->simpleGroupBox);
    ui->verticalLayout_5->removeWidget(ui->adbGroupBox);
    ui->verticalLayout_5->removeWidget(ui->outEdit);
    ui->verticalLayout_6->removeWidget(ui->configGroupBox);
    ui->verticalLayout_6->removeWidget(ui->usbGroupBox);
    ui->verticalLayout_6->removeWidget(ui->wirelessGroupBox);
    ui->verticalLayout_6->removeWidget(m_advancedDisplayGroup);
    while (QLayoutItem *sp = ui->verticalLayout_6->takeAt(0)) {
        delete sp;
    }

    // === LEFT SIDEBAR: Top Strip -> Koneksi Cepat -> Perangkat USB -> Koneksi Wi-Fi -> Log Aktivitas ===
    auto *topStrip = new QFrame(ui->leftWidget);
    topStrip->setProperty("card", true);
    auto *topStripLay = new QHBoxLayout(topStrip);
    topStripLay->setContentsMargins(10, 6, 10, 6);
    topStripLay->setSpacing(8);
    if (ui->horizontalLayout_13) {
        ui->horizontalLayout_13->removeWidget(ui->autoUpdatecheckBox);
    }
    ui->useSingleModeCheck->setParent(topStrip);
    ui->useSingleModeCheck->setText(QStringLiteral("Mode Ringkas"));
    ui->autoUpdatecheckBox->setParent(topStrip);
    ui->autoUpdatecheckBox->setText(QStringLiteral("Auto-Refresh USB"));
    topStripLay->addWidget(ui->useSingleModeCheck);
    topStripLay->addStretch();
    topStripLay->addWidget(ui->autoUpdatecheckBox);

    auto *logGroupBox = new QGroupBox(QStringLiteral("Log Aktivitas"), ui->leftWidget);
    auto *logLayout = new QVBoxLayout(logGroupBox);
    logLayout->setContentsMargins(10, 14, 10, 10);
    logLayout->setSpacing(6);
    auto *logHeadRow = new QHBoxLayout();
    auto *logHint = new QLabel(QStringLiteral("Status & event koneksi real-time"), logGroupBox);
    logHint->setProperty("role", "hint");
    if (ui->horizontalLayout_2) {
        ui->horizontalLayout_2->removeWidget(ui->clearOut);
    }
    ui->clearOut->setParent(logGroupBox);
    ui->clearOut->setText(QStringLiteral("Bersihkan"));
    ui->clearOut->setProperty("btnRole", "chip");
    logHeadRow->addWidget(logHint, 1);
    logHeadRow->addWidget(ui->clearOut, 0);
    ui->outEdit->setParent(logGroupBox);
    logLayout->addLayout(logHeadRow);
    logLayout->addWidget(ui->outEdit, 1);

    ui->verticalLayout_5->addWidget(topStrip, 0);
    ui->verticalLayout_5->addWidget(ui->simpleGroupBox, 0);
    ui->verticalLayout_5->addWidget(ui->usbGroupBox, 0);
    ui->verticalLayout_5->addWidget(ui->wirelessGroupBox, 0);
    ui->verticalLayout_5->addWidget(logGroupBox, 1);

    // === RIGHT PANE: Minimal Studio Header Bar + 6 Organized Tabs ===
    auto *generalPage = new QWidget(configTabs);
    auto *displayPage = new QWidget(configTabs);
    auto *keymapPage = new QWidget(configTabs);
    auto *mobilePage = new QWidget(configTabs);
    m_recoilStudio = new Recoil::RecoilStudioWidget(configTabs);
    auto *advancedPage = new QWidget(configTabs);

    initGeneralTab(generalPage);
    initDisplayTab(displayPage);
    initKeymapTab(keymapPage);
    initMobileTab(mobilePage);
    initAdvancedTab(advancedPage);

    // Original monolithic configGroupBox container is now empty after reparenting its child controls
    ui->configGroupBox->hide();

    configTabs->addTab(generalPage, QStringLiteral("General"));
    configTabs->addTab(displayPage, QStringLiteral("Display"));
    configTabs->addTab(keymapPage, QStringLiteral("Keymap"));
    configTabs->addTab(mobilePage, QStringLiteral("Mobile"));
    configTabs->addTab(m_recoilStudio, QStringLiteral("Macro"));
    configTabs->addTab(advancedPage, QStringLiteral("Advanced"));
    configTabs->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

    ui->verticalLayout_6->setContentsMargins(0, 0, 0, 0);
    ui->verticalLayout_6->setSpacing(10);
    ui->verticalLayout_6->addWidget(createStudioHeaderUi());
    ui->verticalLayout_6->addWidget(configTabs, 1);

    // Clean overall window margins & proportional sidebar width
    ui->horizontalLayout_11->setContentsMargins(14, 14, 14, 14);
    ui->horizontalLayout_11->setSpacing(14);
    ui->leftWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    ui->leftWidget->setMinimumWidth(375);
    ui->leftWidget->setMaximumWidth(425);
    ui->horizontalLayout_11->setStretch(0, 0);
    ui->horizontalLayout_11->setStretch(1, 1);

    ui->startServerBtn->setProperty("btnRole", "primary");
    ui->usbConnectBtn->setProperty("btnRole", "primary");
    ui->wirelessConnectBtn->setProperty("btnRole", "primary");
    ui->applyScriptBtn->setProperty("btnRole", "success");
    ui->stopServerBtn->setProperty("btnRole", "danger");
    ui->stopAllServerBtn->setProperty("btnRole", "danger");
    ui->stopAdbBtn->setProperty("btnRole", "danger");

    polishAndReflowLayouts();

    for (QComboBox *comboBox : findChildren<QComboBox *>()) {
        comboBox->view()->setItemDelegate(new ComboBoxItemDelegate(comboBox->view()));
    }

    QSizePolicy logPolicy = ui->outEdit->sizePolicy();
    logPolicy.setVerticalPolicy(QSizePolicy::Expanding);
    ui->outEdit->setSizePolicy(logPolicy);
    ui->outEdit->setMinimumHeight(86);

    ui->verticalLayout_5->setContentsMargins(0, 0, 0, 0);
    ui->verticalLayout_5->setSpacing(10);

    // Populate keymap dropdown immediately & sync Keymap tuner + Mouse Macro auto-link
    on_refreshGameScriptBtn_clicked();
    connect(ui->gameBox, &QComboBox::currentTextChanged, this, [this](const QString &kmName) {
        loadKeymapTuningFromJson();
        if (m_recoilStudio) {
            m_recoilStudio->onActiveKeymapChanged(kmName);
        }
        if (m_overlayBridge && m_overlayBridge->isConnected()) {
            m_overlayBridge->pushActiveKeymapNow();
        }
        if (!kmName.trimmed().isEmpty()) {
            UserBootConfig bootCfg = Config::getInstance().getUserBootConfig();
            if (bootCfg.gameScript != kmName.trimmed()) {
                bootCfg.gameScript = kmName.trimmed();
                Config::getInstance().setUserBootConfig(bootCfg);
            }
        }
    });
    if (m_recoilStudio && !ui->gameBox->currentText().isEmpty()) {
        m_recoilStudio->onActiveKeymapChanged(ui->gameBox->currentText());
    }
    connect(ui->serialBox, &QComboBox::currentTextChanged, this, &Dialog::on_serialBox_currentIndexChanged);
    connect(ui->adbCommandEdt, &QLineEdit::returnPressed, this, &Dialog::on_adbCommandBtn_clicked);

    setupRichTooltips();
    setWindowTitle(QStringLiteral("QtScrcpy Plus v%1 — All-in-One Android Gaming Hub • by xDiego1st")
                       .arg(QCoreApplication::applicationVersion()));
    resize(1360, 830);
}

void Dialog::initAdvancedDisplayUi()
{
    m_advancedDisplayGroup = new QGroupBox(tr("Advanced display"), this);
    m_advancedDisplayGroup->setCheckable(true);
    m_advancedDisplayGroup->setChecked(false);
    auto *layout = new QFormLayout(m_advancedDisplayGroup);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    m_displayModeBox = new QComboBox(m_advancedDisplayGroup);
    m_displayModeBox->addItem(tr("Primary display"));
    m_displayModeBox->addItem(tr("Existing display ID"));
    m_displayModeBox->addItem(tr("New virtual display"));
    layout->addRow(tr("Display mode"), m_displayModeBox);

    m_displayIdEdit = new QLineEdit(m_advancedDisplayGroup);
    m_displayIdEdit->setPlaceholderText("1");
    layout->addRow(tr("Display ID"), m_displayIdEdit);

    m_newDisplayEdit = new QLineEdit(m_advancedDisplayGroup);
    m_newDisplayEdit->setPlaceholderText("1920x1080/240");
    layout->addRow(tr("Virtual size / DPI"), m_newDisplayEdit);

    m_cropEdit = new QLineEdit(m_advancedDisplayGroup);
    m_cropEdit->setPlaceholderText("width:height:x:y");
    layout->addRow(tr("Crop"), m_cropEdit);

    m_flexDisplayCheck = new QCheckBox(tr("Resize virtual display with window"), m_advancedDisplayGroup);
    layout->addRow(m_flexDisplayCheck);
    m_displayImePolicyBox = new QComboBox(m_advancedDisplayGroup);
    m_displayImePolicyBox->addItem(tr("Server default"), "");
    m_displayImePolicyBox->addItem("local", "local");
    m_displayImePolicyBox->addItem("fallback", "fallback");
    m_displayImePolicyBox->addItem("hide", "hide");
    layout->addRow(tr("IME policy"), m_displayImePolicyBox);
    m_vdSystemDecorationsCheck = new QCheckBox(tr("Show system decorations"), m_advancedDisplayGroup);
    m_vdSystemDecorationsCheck->setChecked(true);
    layout->addRow(m_vdSystemDecorationsCheck);
    m_vdDestroyContentCheck = new QCheckBox(tr("Destroy content on close"), m_advancedDisplayGroup);
    m_vdDestroyContentCheck->setChecked(true);
    layout->addRow(m_vdDestroyContentCheck);

    // Session Keep-Active & Start App controls (mounted in Tab 1 General)
    m_keepActiveCheck = new QCheckBox(QStringLiteral("Keep device active"), this);
    m_startAppRowWidget = new QWidget(this);
    auto *startAppLayout = new QHBoxLayout(m_startAppRowWidget);
    startAppLayout->setContentsMargins(0, 0, 0, 0);
    startAppLayout->setSpacing(6);
    m_startAppBox = new QComboBox(m_startAppRowWidget);
    m_startAppBox->setEditable(true);
    m_startAppBox->setInsertPolicy(QComboBox::NoInsert);
    m_startAppBox->setPlaceholderText(QStringLiteral("com.android.settings (opsional)"));
    m_startAppBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_refreshAppsBtn = new QPushButton(QStringLiteral("↻ Refresh App"), m_startAppRowWidget);
    m_refreshAppsBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    startAppLayout->addWidget(m_startAppBox, 1);
    startAppLayout->addWidget(m_refreshAppsBtn, 0);

    connect(m_displayModeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &Dialog::updateAdvancedDisplayUi);
    connect(m_flexDisplayCheck, &QCheckBox::toggled, this, &Dialog::updateAdvancedDisplayUi);
    connect(m_refreshAppsBtn, &QPushButton::clicked, this, &Dialog::refreshApps);
    updateAdvancedDisplayUi();
}

void Dialog::initAdvancedConfigUi(QWidget *parent)
{
    auto *pageLayout = new QVBoxLayout(parent);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    auto *scrollArea = new QScrollArea(parent);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget(scrollArea);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);

    auto *group = new QGroupBox(tr("Application configuration"), content);
    auto *layout = new QFormLayout(group);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    m_configLanguageBox = new QComboBox(group);
    m_configLanguageBox->addItem(tr("Automatic"), "Auto");
    m_configLanguageBox->addItem("简体中文", "zh_CN");
    m_configLanguageBox->addItem("English", "en_US");
    m_configLanguageBox->addItem("日本語", "ja_JP");
    m_configLanguageBox->addItem("한국어", "ko_KR");
    layout->addRow(tr("Language"), m_configLanguageBox);

    m_configTitleEdit = new QLineEdit(group);
    layout->addRow(tr("Window title"), m_configTitleEdit);

    m_configPushPathEdit = new QLineEdit(group);
    m_configPushPathEdit->setPlaceholderText("/sdcard/");
    layout->addRow(tr("Push file path"), m_configPushPathEdit);

    m_configMaxFpsSpin = new QSpinBox(group);
    m_configMaxFpsSpin->setRange(0, 1000);
    m_configMaxFpsSpin->setSpecialValueText(tr("Unlimited"));
    layout->addRow(tr("Maximum FPS"), m_configMaxFpsSpin);

    m_configRenderExpiredCheck = new QCheckBox(tr("Render expired video frames"), group);
    layout->addRow(m_configRenderExpiredCheck);

    m_configOpenGlBox = new QComboBox(group);
    m_configOpenGlBox->addItem(tr("Automatic"), -1);
    m_configOpenGlBox->addItem(tr("Software OpenGL"), 0);
    m_configOpenGlBox->addItem(tr("OpenGL ES"), 1);
    m_configOpenGlBox->addItem(tr("Desktop OpenGL"), 2);
    m_configOpenGlBox->setToolTip(tr("Takes effect after restarting QtScrcpy."));
    layout->addRow(tr("OpenGL backend"), m_configOpenGlBox);

    m_configServerPathEdit = new QLineEdit(group);
    m_configServerPathEdit->setPlaceholderText("/data/local/tmp/scrcpy-server.jar");
    layout->addRow(tr("Device server path"), m_configServerPathEdit);

    m_configAdbPathEdit = new QLineEdit(group);
    m_configAdbPathEdit->setPlaceholderText(tr("Use bundled ADB"));
    layout->addRow(tr("ADB executable"), m_configAdbPathEdit);

    m_configCodecOptionsEdit = new QLineEdit(group);
    m_configCodecOptionsEdit->setPlaceholderText("profile=1,level=2");
    layout->addRow(tr("Codec options"), m_configCodecOptionsEdit);

    m_configCodecNameEdit = new QLineEdit(group);
    m_configCodecNameEdit->setPlaceholderText("OMX.qcom.video.encoder.avc");
    layout->addRow(tr("Codec name"), m_configCodecNameEdit);

    m_configLogLevelBox = new QComboBox(group);
    m_configLogLevelBox->addItem("verbose", "verbose");
    m_configLogLevelBox->addItem("debug", "debug");
    m_configLogLevelBox->addItem("info", "info");
    m_configLogLevelBox->addItem("warn", "warn");
    m_configLogLevelBox->addItem("error", "error");
    layout->addRow(tr("Log level"), m_configLogLevelBox);

    auto *buttons = new QHBoxLayout();
    auto *openConfigButton = new QPushButton(tr("Open Config Directory"), group);
    auto *openKeymapButton = new QPushButton(tr("Open Keymap Directory"), group);
    auto *saveButton = new QPushButton(tr("Save"), group);
    buttons->addWidget(openConfigButton);
    buttons->addWidget(openKeymapButton);
    buttons->addStretch();
    buttons->addWidget(saveButton);
    layout->addRow(buttons);

    contentLayout->addWidget(group);
    contentLayout->addStretch();
    scrollArea->setWidget(content);
    pageLayout->addWidget(scrollArea);

    connect(openConfigButton, &QPushButton::clicked, this, [this] {
        openUserDirectory(Config::getInstance().getConfigDirectory());
    });
    connect(openKeymapButton, &QPushButton::clicked, this, [this] {
        openUserDirectory(getKeyMapPath());
    });
    connect(saveButton, &QPushButton::clicked, this, &Dialog::saveAdvancedConfig);
    loadAdvancedConfig();
}

void Dialog::loadAdvancedConfig()
{
    Config &config = Config::getInstance();
    m_configLanguageBox->setCurrentIndex(qMax(0, m_configLanguageBox->findData(config.getLanguage())));
    m_configTitleEdit->setText(config.getTitle());
    m_configPushPathEdit->setText(config.getPushFilePath());
    m_configMaxFpsSpin->setValue(qBound(0, config.getMaxFps(), m_configMaxFpsSpin->maximum()));
    m_configRenderExpiredCheck->setChecked(config.getRenderExpiredFrames() != 0);
    m_configOpenGlBox->setCurrentIndex(qMax(0, m_configOpenGlBox->findData(config.getDesktopOpenGL())));
    m_configServerPathEdit->setText(config.getServerPath());
    m_configAdbPathEdit->setText(config.getAdbPath());
    m_configCodecOptionsEdit->setText(config.getCodecOptions());
    m_configCodecNameEdit->setText(config.getCodecName());
    m_configLogLevelBox->setCurrentIndex(qMax(0, m_configLogLevelBox->findData(config.getLogLevel())));
}

void Dialog::saveAdvancedConfig()
{
    QString pushPath = m_configPushPathEdit->text().trimmed();
    if (!pushPath.isEmpty() && !pushPath.endsWith('/')) {
        pushPath += '/';
    }

    QMap<QString, QVariant> values;
    values.insert("Language", m_configLanguageBox->currentData());
    values.insert("WindowTitle", m_configTitleEdit->text().trimmed());
    values.insert("PushFilePath", pushPath);
    values.insert("MaxFps", m_configMaxFpsSpin->value());
    values.insert("RenderExpiredFrames", m_configRenderExpiredCheck->isChecked() ? 1 : 0);
    values.insert("UseDesktopOpenGL", m_configOpenGlBox->currentData());
    values.insert("ServerPath", m_configServerPathEdit->text().trimmed());
    values.insert("AdbPath", m_configAdbPathEdit->text().trimmed());
    values.insert("CodecOptions", m_configCodecOptionsEdit->text().trimmed());
    values.insert("CodecName", m_configCodecNameEdit->text().trimmed());
    values.insert("LogLevel", m_configLogLevelBox->currentData());

    if (!Config::getInstance().updateCommonConfig(values)) {
        QMessageBox::warning(this, tr("Save failed"), tr("Unable to save config.ini."));
        return;
    }
    m_configPushPathEdit->setText(pushPath);
    QMessageBox::information(this, tr("Configuration saved"),
                             tr("The settings were saved to config.ini. Restart QtScrcpy for all changes to take effect."));
}

void Dialog::openUserDirectory(const QString &path)
{
    if (!QDir().mkpath(path) || !QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        QMessageBox::warning(this, tr("Open directory failed"), path);
    }
}

void Dialog::updateAdvancedDisplayUi()
{
    if (!m_displayModeBox) {
        return;
    }
    const bool existing = m_displayModeBox->currentIndex() == 1;
    const bool virtualDisplay = m_displayModeBox->currentIndex() == 2;
    m_displayIdEdit->setEnabled(existing);
    m_newDisplayEdit->setEnabled(virtualDisplay);
    m_flexDisplayCheck->setEnabled(virtualDisplay);
    if (!virtualDisplay) {
        m_flexDisplayCheck->setChecked(false);
    }
    m_displayImePolicyBox->setEnabled(virtualDisplay);
    m_vdSystemDecorationsCheck->setEnabled(virtualDisplay);
    m_vdDestroyContentCheck->setEnabled(virtualDisplay);
    m_cropEdit->setEnabled(!m_flexDisplayCheck->isChecked());
}

void Dialog::updateBootConfig(bool toView)
{
    if (toView) {
        UserBootConfig config = Config::getInstance().getUserBootConfig();

        if (config.bitRate == 0) {
            ui->bitRateBox->setCurrentText("Mbps");
        } else if (config.bitRate % 1000000 == 0) {
            ui->bitRateEdit->setText(QString::number(config.bitRate / 1000000));
            ui->bitRateBox->setCurrentText("Mbps");
        } else {
            ui->bitRateEdit->setText(QString::number(config.bitRate / 1000));
            ui->bitRateBox->setCurrentText("Kbps");
        }

        ui->maxSizeBox->setCurrentIndex(config.maxSizeIndex);
        ui->formatBox->setCurrentIndex(config.recordFormatIndex);
        ui->recordPathEdt->setText(config.recordPath);
        ui->lockOrientationBox->setCurrentIndex(config.lockOrientationIndex);
        ui->framelessCheck->setChecked(config.framelessWindow);
        ui->recordScreenCheck->setChecked(config.recordScreen);
        ui->notDisplayCheck->setChecked(config.recordBackground);
        ui->useReverseCheck->setChecked(config.reverseConnect);
        ui->fpsCheck->setChecked(config.showFPS);
        ui->alwaysTopCheck->setChecked(config.windowOnTop);
        ui->closeScreenCheck->setChecked(config.autoOffScreen);
        ui->stayAwakeCheck->setChecked(config.keepAlive);
        ui->useSingleModeCheck->setChecked(config.simpleMode);
        ui->autoUpdatecheckBox->setChecked(config.autoUpdateDevice);
        ui->showToolbar->setChecked(config.showToolbar);
        ui->quitOnCloseCheck->setChecked(config.quitOnClose);
        ui->decodeModeBox->setCurrentIndex(config.decodeMode);
        ui->codecModeBox->setCurrentIndex(config.codecModeIndex);

        // Restore encoder preset dialog state (if dialog was previously opened)
        if (m_presetDialog) {
            m_presetDialog->setLevel(config.presetLevel);
        }
        ui->videoSourceBox->setCurrentIndex(config.videoSource);
        ui->cameraFacingBox->setCurrentIndex(qBound(0, config.cameraFacing, 1));
        if (m_advancedDisplayGroup) {
            m_advancedDisplayGroup->setChecked(config.advancedDisplay);
            m_displayModeBox->setCurrentIndex(qBound(0, config.displayMode, 2));
            m_displayIdEdit->setText(config.displayId);
            m_newDisplayEdit->setText(config.newDisplay);
            m_cropEdit->setText(config.crop);
            m_flexDisplayCheck->setChecked(config.flexDisplay);
            m_displayImePolicyBox->setCurrentIndex(qMax(0, m_displayImePolicyBox->findData(config.displayImePolicy)));
            m_vdSystemDecorationsCheck->setChecked(config.vdSystemDecorations);
            m_vdDestroyContentCheck->setChecked(config.vdDestroyContent);
            updateAdvancedDisplayUi();
        }
        if (m_keepActiveCheck) {
            m_keepActiveCheck->setChecked(config.keepActive);
        }
        if (m_startAppBox) {
            m_startAppBox->setEditText(config.startApp);
        }
        if (m_autoInstallCompanionCheck) {
            m_autoInstallCompanionCheck->setChecked(config.autoInstallCompanion);
        }
        if (ui->gameBox && ui->gameBox->count() > 0) {
            int kmIdx = !config.gameScript.isEmpty() ? ui->gameBox->findText(config.gameScript) : -1;
            if (kmIdx < 0) {
                kmIdx = ui->gameBox->findText(QStringLiteral("gameforpeace.json"));
            }
            if (kmIdx >= 0) {
                ui->gameBox->setCurrentIndex(kmIdx);
            }
        }
        updateVideoSourceUi();
    } else {
        UserBootConfig config = Config::getInstance().getUserBootConfig();

        config.bitRate = getBitRate();
        config.maxSizeIndex = ui->maxSizeBox->currentIndex();
        config.recordFormatIndex = ui->formatBox->currentIndex();
        config.recordPath = ui->recordPathEdt->text();
        config.lockOrientationIndex = ui->lockOrientationBox->currentIndex();
        config.recordScreen = ui->recordScreenCheck->isChecked();
        config.recordBackground = ui->notDisplayCheck->isChecked();
        config.reverseConnect = ui->useReverseCheck->isChecked();
        config.showFPS = ui->fpsCheck->isChecked();
        config.windowOnTop = ui->alwaysTopCheck->isChecked();
        config.autoOffScreen = ui->closeScreenCheck->isChecked();
        config.framelessWindow = ui->framelessCheck->isChecked();
        config.keepAlive = ui->stayAwakeCheck->isChecked();
        config.simpleMode = ui->useSingleModeCheck->isChecked();
        config.autoUpdateDevice = ui->autoUpdatecheckBox->isChecked();
        config.showToolbar = ui->showToolbar->isChecked();
        config.quitOnClose = ui->quitOnCloseCheck->isChecked();
        config.decodeMode = ui->decodeModeBox->currentIndex();
        config.codecModeIndex = ui->codecModeBox->currentIndex();

        // Save encoder preset dialog state (if opened)
        if (m_presetDialog) {
            config.presetLevel = m_presetDialog->selectedLevel();
        }

        config.videoSource = ui->videoSourceBox->currentIndex();
        config.cameraFacing = qMin(ui->cameraFacingBox->currentIndex(), 1);
        if (m_advancedDisplayGroup) {
            config.advancedDisplay = m_advancedDisplayGroup->isChecked();
            config.displayMode = m_displayModeBox->currentIndex();
            config.displayId = m_displayIdEdit->text().trimmed();
            config.newDisplay = m_newDisplayEdit->text().trimmed();
            config.crop = m_cropEdit->text().trimmed();
            config.flexDisplay = m_flexDisplayCheck->isChecked();
            config.displayImePolicy = m_displayImePolicyBox->currentData().toString();
            config.vdSystemDecorations = m_vdSystemDecorationsCheck->isChecked();
            config.vdDestroyContent = m_vdDestroyContentCheck->isChecked();
        }
        if (m_keepActiveCheck) {
            config.keepActive = m_keepActiveCheck->isChecked();
        }
        if (m_startAppBox) {
            config.startApp = m_startAppBox->currentData().toString();
            if (config.startApp.isEmpty()) {
                config.startApp = m_startAppBox->currentText().trimmed();
            }
        }
        if (m_autoInstallCompanionCheck) {
            config.autoInstallCompanion = m_autoInstallCompanionCheck->isChecked();
        }
        if (ui->gameBox && !ui->gameBox->currentText().trimmed().isEmpty()) {
            config.gameScript = ui->gameBox->currentText().trimmed();
        }

        // 保存当前IP到历史记录
        QString currentIp = ui->deviceIpEdt->currentText().trimmed();
        if (!currentIp.isEmpty()) {
            saveIpHistory(currentIp);
        }

        Config::getInstance().setUserBootConfig(config);
    }
}

void Dialog::execAdbCmd()
{
    if (checkAdbRun()) {
        return;
    }
    QString cmd = ui->adbCommandEdt->text().trimmed();
    outLog("adb " + cmd, false);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    m_adb.execute(ui->serialBox->currentText().trimmed(), cmd.split(" ", Qt::SkipEmptyParts));
#else
    m_adb.execute(ui->serialBox->currentText().trimmed(), cmd.split(" ", QString::SkipEmptyParts));
#endif
}

void Dialog::delayMs(int ms)
{
    QTime dieTime = QTime::currentTime().addMSecs(ms);

    while (QTime::currentTime() < dieTime) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }
}

QString Dialog::getGameScript(const QString &fileName)
{
    if (fileName.isEmpty()) {
        return "";
    }

    QFile loadFile(getKeyMapPath() + "/" + fileName);
    if (!loadFile.exists()) {
        loadFile.setFileName(getDefaultKeyMapPath() + "/" + fileName);
    }
    if (!loadFile.open(QIODevice::ReadOnly)) {
        outLog("open file failed:" + fileName, true);
        return "";
    }

    QString ret = loadFile.readAll();
    loadFile.close();
    return ret;
}

void Dialog::slotActivated(QSystemTrayIcon::ActivationReason reason)
{
    switch (reason) {
    case QSystemTrayIcon::Trigger:
#ifdef Q_OS_WIN32
        this->show();
#endif
        break;
    default:
        break;
    }
}

void Dialog::bringToFront()
{
    show();
    setWindowState((windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
    raise();
    activateWindow();
}

void Dialog::closeEvent(QCloseEvent *event)
{
    if (ui->quitOnCloseCheck->isChecked()) {
        // The user opted out of the system tray: closing the window quits the app.
        // Ignore the event (instead of accepting it) so WA_DeleteOnClose does not
        // delete this dialog here; main() deletes it after the event loop returns.
        m_hideIcon->hide();
        event->ignore();
        qApp->quit();
        return;
    }

    this->hide();
    if (!Config::getInstance().getTrayMessageShown()) {
        Config::getInstance().setTrayMessageShown(true);
        m_hideIcon->showMessage(tr("Notice"),
                                tr("Hidden here!"),
                                QSystemTrayIcon::Information,
                                3000);
    }
    event->ignore();
}

void Dialog::on_updateDevice_clicked()
{
    if (checkAdbRun()) {
        return;
    }
    outLog("update devices...", false);
    m_adb.execute("", QStringList() << "devices");
}

void Dialog::updateVideoSourceUi()
{
    const bool camera = ui->videoSourceBox->currentIndex() == qsc::VIDEO_SOURCE_CAMERA;
    ui->cameraFacingLabel->setEnabled(camera);
    ui->cameraFacingBox->setEnabled(camera);
    ui->refreshCameraBtn->setEnabled(camera);
    ui->closeScreenCheck->setEnabled(!camera);
    ui->stayAwakeCheck->setEnabled(!camera);
    ui->gameBox->setEnabled(!camera);
    ui->refreshGameScriptBtn->setEnabled(!camera);
    ui->applyScriptBtn->setEnabled(!camera);
    ui->installSndcpyBtn->setEnabled(!camera);
    ui->startAudioBtn->setEnabled(!camera);
    if (m_advancedDisplayGroup) {
        m_advancedDisplayGroup->setEnabled(!camera);
    }
}

void Dialog::on_videoSourceBox_currentIndexChanged(int)
{
    updateVideoSourceUi();
}

void Dialog::on_startServerBtn_clicked()
{
    outLog("start server...", false);

    // this is ok that "original" toUshort is 0
    quint16 videoSize = ui->maxSizeBox->currentText().trimmed().toUShort();
    qsc::DeviceParams params;
    params.serial = ui->serialBox->currentText().trimmed();
    params.maxSize = videoSize;
    params.bitRate = getBitRate();
    // on devices with Android >= 10, the capture frame rate can be limited
    params.maxFps = static_cast<quint32>(Config::getInstance().getMaxFps());
    params.videoSource = static_cast<qsc::VideoSource>(ui->videoSourceBox->currentIndex());
    params.cameraFacing = ui->cameraFacingBox->currentIndex() == 1
            ? qsc::CAMERA_FACING_FRONT
            : qsc::CAMERA_FACING_BACK;
    params.cameraId = ui->cameraFacingBox->currentData().toString();
    const bool camera = params.videoSource == qsc::VIDEO_SOURCE_CAMERA;
    params.closeScreen = !camera && ui->closeScreenCheck->isChecked();
    params.useReverse = ui->useReverseCheck->isChecked();
    params.display = !ui->notDisplayCheck->isChecked();
    params.renderExpiredFrames = Config::getInstance().getRenderExpiredFrames();
    if (ui->lockOrientationBox->currentIndex() > 0) {
        params.captureOrientationLock = 1;
        params.captureOrientation = (ui->lockOrientationBox->currentIndex() - 1) * 90;
    }
    // Camera sensors expose their video stream in landscape by default. Rotate
    // the default camera preview to portrait, while preserving an explicit
    // orientation selected by the user.
    if (camera && params.captureOrientationLock == 0) {
        params.captureOrientation = 90;
    }
    params.stayAwake = !camera && ui->stayAwakeCheck->isChecked();
    params.recordFile = ui->recordScreenCheck->isChecked();
    params.recordPath = ui->recordPathEdt->text().trimmed();
    params.recordFileFormat = ui->formatBox->currentText().trimmed();
    params.serverLocalPath = getServerPath();
    params.serverRemotePath = Config::getInstance().getServerPath();
    params.pushFilePath = Config::getInstance().getPushFilePath();
    params.gameScript = camera ? QString() : getGameScript(ui->gameBox->currentText());
    params.logLevel = Config::getInstance().getLogLevel();
    // Apply an encoder preset (when a preset mode is selected) or the ini default.
    const int codecModeIndex = ui->codecModeBox->currentIndex();
    if (codecModeIndex > 0) {
        const EncoderPreset &preset = EncoderPresetRegistry::all().at(codecModeIndex - 1);
        // Restore from the open dialog's selection, or fall back to the saved tier.
        int level = 1;
        if (m_presetDialog) {
            level = m_presetDialog->selectedLevel();
        } else {
            level = Config::getInstance().getUserBootConfig().presetLevel;
        }
        QString codecOptions;
        quint32 bitRate = 0;
        preset.buildParams(level, codecOptions, bitRate);
        params.codecOptions = codecOptions;
        if (!preset.codecName.isEmpty()) {
            params.codecName = preset.codecName;
        }
        if (bitRate > 0) {
            params.bitRate = bitRate;
        }
    } else {
        params.codecOptions = Config::getInstance().getCodecOptions();
        params.codecName = Config::getInstance().getCodecName();
    }
    params.scid = QRandomGenerator::global()->bounded(1, 10000) & 0x7FFFFFFF;
    params.decodeMode = ui->decodeModeBox->currentIndex();
    if (!camera) {
        if (m_keepActiveCheck) {
            params.keepActive = m_keepActiveCheck->isChecked();
        }
        if (m_startAppBox) {
            params.startApp = m_startAppBox->currentData().toString();
            if (params.startApp.isEmpty()) {
                params.startApp = m_startAppBox->currentText().trimmed();
            }
        }
    }
    // Disabled widgets may remain checked from persisted settings. Advanced
    // display options are not valid for camera capture, so never copy them
    // into camera session parameters.
    if (!camera && m_advancedDisplayGroup && m_advancedDisplayGroup->isChecked()) {
        const int displayMode = m_displayModeBox->currentIndex();
        if (displayMode == 1) {
            bool ok = false;
            const int displayId = m_displayIdEdit->text().trimmed().toInt(&ok);
            if (!ok || displayId < 0) {
                outLog(tr("invalid display ID"));
                return;
            }
            params.displayId = displayId;
        } else if (displayMode == 2) {
            params.newDisplay = m_newDisplayEdit->text().trimmed();
            if (params.newDisplay.isEmpty()) {
                // Match scrcpy's flex default (1280x960 at 160 dpi) while
                // keeping the command-line parameter explicit.
                params.newDisplay = "1280x960/160";
            }
            params.flexDisplay = m_flexDisplayCheck->isChecked();
            params.vdSystemDecorations = m_vdSystemDecorationsCheck->isChecked();
            params.vdDestroyContent = m_vdDestroyContentCheck->isChecked();
            params.displayImePolicy = m_displayImePolicyBox->currentData().toString();
        }
        // scrcpy forbids crop with flex display. Preserve the entered value
        // for a later non-flex session, but never pass it to the server.
        params.crop = params.flexDisplay ? QString() : m_cropEdit->text().trimmed();
    }
    if (params.flexDisplay && (params.newDisplay.isEmpty() || !params.display || !params.crop.isEmpty())) {
        outLog(tr("flex display requires video, a new virtual display, and no crop"));
        return;
    }

    const bool needsVirtualDisplayCheck = !params.newDisplay.isEmpty();
    if (!camera && !needsVirtualDisplayCheck) {
        qsc::IDeviceManage::getInstance().connectDevice(params);
        return;
    }

    auto *versionAdb = new qsc::AdbProcess(this);
    connect(versionAdb, &qsc::AdbProcess::adbProcessResult, this,
            [this, versionAdb, camera, params](qsc::AdbProcess::ADB_EXEC_RESULT result) {
        if (result == qsc::AdbProcess::AER_SUCCESS_EXEC) {
            bool ok = false;
            const int sdk = versionAdb->getStdOut().trimmed().toInt(&ok);
            const int minimumSdk = camera ? 31 : 29;
            if (ok && sdk >= minimumSdk) {
                qsc::IDeviceManage::getInstance().connectDevice(params);
            } else {
                outLog(camera ? tr("camera preview requires Android 12 or later")
                              : tr("virtual display requires Android 10 or later"));
            }
            versionAdb->deleteLater();
        } else if (result == qsc::AdbProcess::AER_ERROR_EXEC
                   || result == qsc::AdbProcess::AER_ERROR_START
                   || result == qsc::AdbProcess::AER_ERROR_MISSING_BINARY) {
            outLog(tr("could not verify Android version for camera preview"));
            versionAdb->deleteLater();
        }
    });
    versionAdb->execute(params.serial, QStringList() << "shell" << "getprop" << "ro.build.version.sdk");
}

void Dialog::on_refreshCameraBtn_clicked()
{
    const QString serial = ui->serialBox->currentText().trimmed();
    if (serial.isEmpty()) {
        outLog(tr("no device"));
        return;
    }
    if (qsc::IDeviceManage::getInstance().getDevice(serial)) {
        outLog(tr("stop preview first"));
        return;
    }

    ui->refreshCameraBtn->setEnabled(false);
    ui->refreshCameraBtn->setText("...");

    auto *pushAdb = new qsc::AdbProcess(this);
    connect(pushAdb, &qsc::AdbProcess::adbProcessResult, this,
            [this, pushAdb, serial](qsc::AdbProcess::ADB_EXEC_RESULT result) {
        if (result == qsc::AdbProcess::AER_SUCCESS_EXEC) {
            pushAdb->deleteLater();

            auto *listAdb = new qsc::AdbProcess(this);
            connect(listAdb, &qsc::AdbProcess::adbProcessResult, this,
                    [this, listAdb](qsc::AdbProcess::ADB_EXEC_RESULT listResult) {
                if (listResult == qsc::AdbProcess::AER_SUCCESS_START) {
                    return;
                }
                ui->refreshCameraBtn->setText(tr("refresh"));
                ui->refreshCameraBtn->setEnabled(ui->videoSourceBox->currentIndex() == qsc::VIDEO_SOURCE_CAMERA);

                if (listResult != qsc::AdbProcess::AER_SUCCESS_EXEC) {
                    outLog(tr("camera refresh failed"));
                    listAdb->deleteLater();
                    return;
                }

                const QString output = listAdb->getStdOut() + '\n' + listAdb->getErrorOut();
                const QRegularExpression pattern(R"(--camera-id=(\S+)\s+\(([^,\)]+))");
                QRegularExpressionMatchIterator matches = pattern.globalMatch(output);

                const int facingIndex = ui->cameraFacingBox->currentIndex();
                ui->cameraFacingBox->clear();
                ui->cameraFacingBox->addItem(tr("back"));
                ui->cameraFacingBox->addItem(tr("front"));

                int cameraCount = 0;
                while (matches.hasNext()) {
                    const QRegularExpressionMatch match = matches.next();
                    const QString cameraId = match.captured(1);
                    const QString facing = match.captured(2).trimmed();
                    ui->cameraFacingBox->addItem(QString("%1 (%2)").arg(cameraId, facing), cameraId);
                    ++cameraCount;
                }

                ui->cameraFacingBox->setCurrentIndex(qMin(facingIndex, ui->cameraFacingBox->count() - 1));
                outLog(cameraCount ? tr("camera refreshed") : tr("no camera"));
                listAdb->deleteLater();
            });

            QStringList args;
            args << "shell";
            args << QString("CLASSPATH=%1").arg(Config::getInstance().getServerPath());
            args << "app_process" << "/" << "com.genymobile.scrcpy.Server" << "4.1";
            args << "list_cameras=true" << "log_level=info";
            listAdb->execute(serial, args);
        } else if (result == qsc::AdbProcess::AER_ERROR_EXEC
                   || result == qsc::AdbProcess::AER_ERROR_START
                   || result == qsc::AdbProcess::AER_ERROR_MISSING_BINARY) {
            ui->refreshCameraBtn->setText(tr("refresh"));
            ui->refreshCameraBtn->setEnabled(ui->videoSourceBox->currentIndex() == qsc::VIDEO_SOURCE_CAMERA);
            outLog(tr("camera refresh failed"));
            pushAdb->deleteLater();
        }
    });
    pushAdb->push(serial, getServerPath(), Config::getInstance().getServerPath());
}

void Dialog::refreshApps()
{
    const QString serial = ui->serialBox->currentText().trimmed();
    if (serial.isEmpty()) {
        outLog(tr("no device"));
        return;
    }
    if (qsc::IDeviceManage::getInstance().getDevice(serial)) {
        outLog(tr("stop server first"));
        return;
    }

    m_refreshAppsBtn->setEnabled(false);
    m_refreshAppsBtn->setText("...");

    auto restoreRefreshButton = [this]() {
        m_refreshAppsBtn->setText(tr("refresh"));
        m_refreshAppsBtn->setEnabled(ui->videoSourceBox->currentIndex() == qsc::VIDEO_SOURCE_DISPLAY);
    };

    auto *pushAdb = new qsc::AdbProcess(this);
    connect(pushAdb, &qsc::AdbProcess::adbProcessResult, this,
            [this, pushAdb, serial, restoreRefreshButton](qsc::AdbProcess::ADB_EXEC_RESULT result) {
        if (result == qsc::AdbProcess::AER_SUCCESS_EXEC) {
            pushAdb->deleteLater();

            auto *listAdb = new qsc::AdbProcess(this);
            connect(listAdb, &qsc::AdbProcess::adbProcessResult, this,
                    [this, listAdb, restoreRefreshButton](qsc::AdbProcess::ADB_EXEC_RESULT listResult) {
                if (listResult == qsc::AdbProcess::AER_SUCCESS_START) {
                    return;
                }
                restoreRefreshButton();

                if (listResult != qsc::AdbProcess::AER_SUCCESS_EXEC) {
                    outLog(tr("app refresh failed"));
                    listAdb->deleteLater();
                    return;
                }

                const QString selected = m_startAppBox->currentData().toString().isEmpty()
                        ? m_startAppBox->currentText().trimmed()
                        : m_startAppBox->currentData().toString();
                const QString output = listAdb->getStdOut() + '\n' + listAdb->getErrorOut();
                const QRegularExpression pattern(
                        R"(^\s*[\*\-]\s+(.+?)\s+([A-Za-z0-9_]+(?:\.[A-Za-z0-9_]+)+)\s*$)",
                        QRegularExpression::MultilineOption);
                QRegularExpressionMatchIterator matches = pattern.globalMatch(output);

                m_startAppBox->clear();
                m_startAppBox->addItem(QString(), QString());
                int appCount = 0;
                while (matches.hasNext()) {
                    const QRegularExpressionMatch match = matches.next();
                    const QString name = match.captured(1).trimmed();
                    const QString packageName = match.captured(2);
                    m_startAppBox->addItem(QString("%1 (%2)").arg(name, packageName), packageName);
                    ++appCount;
                }

                const int selectedIndex = m_startAppBox->findData(selected);
                if (selectedIndex >= 0) {
                    m_startAppBox->setCurrentIndex(selectedIndex);
                } else {
                    m_startAppBox->setEditText(selected);
                }
                outLog(appCount ? tr("apps refreshed") : tr("no launchable app"));
                listAdb->deleteLater();
            });

            QStringList args;
            args << "shell";
            args << QString("CLASSPATH=%1").arg(Config::getInstance().getServerPath());
            args << "app_process" << "/" << "com.genymobile.scrcpy.Server" << "4.1";
            args << "list_apps=true" << "log_level=info";
            listAdb->execute(serial, args);
        } else if (result == qsc::AdbProcess::AER_ERROR_EXEC
                   || result == qsc::AdbProcess::AER_ERROR_START
                   || result == qsc::AdbProcess::AER_ERROR_MISSING_BINARY) {
            restoreRefreshButton();
            outLog(tr("app refresh failed"));
            pushAdb->deleteLater();
        }
    });
    pushAdb->push(serial, getServerPath(), Config::getInstance().getServerPath());
}

void Dialog::on_stopServerBtn_clicked()
{
    if (qsc::IDeviceManage::getInstance().disconnectDevice(ui->serialBox->currentText().trimmed())) {
        outLog("stop server");
    }
}

void Dialog::on_wirelessConnectBtn_clicked()
{
    if (checkAdbRun()) {
        return;
    }
    QString addr = ui->deviceIpEdt->currentText().trimmed();
    if (addr.isEmpty()) {
        outLog("error: device ip is null", false);
        return;
    }

    if (!ui->devicePortEdt->currentText().isEmpty()) {
        addr += ":";
        addr += ui->devicePortEdt->currentText().trimmed();
    } else if (!ui->devicePortEdt->lineEdit()->placeholderText().isEmpty()) {
        addr += ":";
        addr += ui->devicePortEdt->lineEdit()->placeholderText().trimmed();
    } else {
        outLog("error: device port is null", false);
        return;
    }

    // 保存IP历史记录 - 只保存IP部分,不包含端口
    QString ip = addr.split(":").first();
    if (!ip.isEmpty()) {
        saveIpHistory(ip);
    }
    
    // 保存端口历史记录
    QString port = addr.split(":").last();
    if (!port.isEmpty() && port != ip) {
        savePortHistory(port);
    }

    outLog("wireless connect...", false);
    QStringList adbArgs;
    adbArgs << "connect";
    adbArgs << addr;
    m_adb.execute("", adbArgs);
}

void Dialog::on_startAdbdBtn_clicked()
{
    if (checkAdbRun()) {
        return;
    }
    outLog("start devices adbd...", false);
    // adb tcpip 5555
    QStringList adbArgs;
    adbArgs << "tcpip";
    adbArgs << "5555";
    m_adb.execute(ui->serialBox->currentText().trimmed(), adbArgs);
}

void Dialog::outLog(const QString &log, bool newLine)
{
    // avoid sub thread update ui
    QString backLog = log;
    QTimer::singleShot(0, this, [this, backLog, newLine]() {
        ui->outEdit->append(backLog);
        if (newLine) {
            ui->outEdit->append("<br/>");
        }
    });
}

bool Dialog::filterLog(const QString &log)
{
    if (log.contains("app_proces")) {
        return true;
    }
    if (log.contains("Unable to set geometry")) {
        return true;
    }
    return false;
}

bool Dialog::checkAdbRun()
{
    if (m_adb.isRuning()) {
        outLog("wait for the end of the current command to run");
    }
    return m_adb.isRuning();
}

void Dialog::on_getIPBtn_clicked()
{
    if (checkAdbRun()) {
        return;
    }

    outLog("get ip...", false);
    // adb -s P7C0218510000537 shell ifconfig wlan0
    // or
    // adb -s P7C0218510000537 shell ip -f inet addr show wlan0
    QStringList adbArgs;
#if 0
    adbArgs << "shell";
    adbArgs << "ip";
    adbArgs << "-f";
    adbArgs << "inet";
    adbArgs << "addr";
    adbArgs << "show";
    adbArgs << "wlan0";
#else
    adbArgs << "shell";
    adbArgs << "ifconfig";
    adbArgs << "wlan0";
#endif
    m_adb.execute(ui->serialBox->currentText().trimmed(), adbArgs);
}

void Dialog::getIPbyIp()
{
    if (checkAdbRun()) {
        return;
    }

    QStringList adbArgs;
    adbArgs << "shell";
    adbArgs << "ip -o a";

    m_adb.execute(ui->serialBox->currentText().trimmed(), adbArgs);
}

void Dialog::onDeviceConnected(bool success, const QString &serial, const QString &deviceName, const QSize &size)
{
    Q_UNUSED(deviceName);
    if (!success) {
        return;
    }
    m_connectedSerials.insert(serial);
    auto videoForm = new VideoForm(ui->framelessCheck->isChecked(), Config::getInstance().getSkin(), ui->showToolbar->isChecked(), ui->decodeModeBox->currentIndex());
    videoForm->setSerial(serial);

    qsc::IDeviceManage::getInstance().getDevice(serial)->setUserData(static_cast<void*>(videoForm));
    qsc::IDeviceManage::getInstance().getDevice(serial)->registerDeviceObserver(videoForm);


    videoForm->showFPS(ui->fpsCheck->isChecked());

    if (ui->alwaysTopCheck->isChecked()) {
        videoForm->staysOnTop();
    }

#ifndef Q_OS_WIN32
    // must be show before updateShowSize
    videoForm->show();
#endif
    QString name = Config::getInstance().getNickName(serial);
    if (name.isEmpty()) {
        name = Config::getInstance().getTitle();
    }
    videoForm->setWindowTitle(name + "-" + serial);
    videoForm->updateShowSize(size);

    bool deviceVer = size.height() > size.width();
    QRect rc = Config::getInstance().getRect(serial);
    bool rcVer = rc.height() > rc.width();
    // same width/height rate
    if (rc.isValid() && (deviceVer == rcVer)) {
        // mark: resize is for fix setGeometry magneticwidget bug
        videoForm->resize(rc.size());
        videoForm->setGeometry(rc);
    }

#ifdef Q_OS_WIN32
    // windows是show太早可以看到resize的过程
    QTimer::singleShot(200, videoForm, [videoForm](){videoForm->show();});
#endif

    GroupController::instance().addDevice(serial);

    if (m_companionInstaller) {
        const bool autoInstall = m_autoInstallCompanionCheck ? m_autoInstallCompanionCheck->isChecked() : false;
        m_companionInstaller->checkDeviceCompanion(serial, autoInstall);
    }
    if (m_overlayBridge) {
        m_overlayBridge->startSession(serial);
    }
    updateConnectionDoctorBadges();
}

void Dialog::onDeviceDisconnected(QString serial)
{
    m_connectedSerials.remove(serial);
    if (m_overlayBridge && m_overlayBridge->activeSerial() == serial) {
        m_overlayBridge->stopSession();
    }
    GroupController::instance().removeDevice(serial);
    auto device = qsc::IDeviceManage::getInstance().getDevice(serial);
    if (!device) {
        return;
    }
    auto data = device->getUserData();
    if (data) {
        VideoForm* vf = static_cast<VideoForm*>(data);
        qsc::IDeviceManage::getInstance().getDevice(serial)->deRegisterDeviceObserver(vf);
        vf->close();
        vf->deleteLater();
    }
}

void Dialog::on_wirelessDisConnectBtn_clicked()
{
    if (checkAdbRun()) {
        return;
    }
    QString addr = ui->deviceIpEdt->currentText().trimmed();
    outLog("wireless disconnect...", false);
    QStringList adbArgs;
    adbArgs << "disconnect";
    adbArgs << addr;
    m_adb.execute("", adbArgs);
}

void Dialog::on_selectRecordPathBtn_clicked()
{
    QFileDialog::Options options = QFileDialog::DontResolveSymlinks | QFileDialog::ShowDirsOnly;
    QString directory = QFileDialog::getExistingDirectory(this, tr("select path"), "", options);
    ui->recordPathEdt->setText(directory);
}

void Dialog::on_recordPathEdt_textChanged(const QString &arg1)
{
    ui->recordPathEdt->setToolTip(arg1.trimmed());
    ui->notDisplayCheck->setCheckable(!arg1.trimmed().isEmpty());
}

void Dialog::on_adbCommandBtn_clicked()
{
    execAdbCmd();
}

void Dialog::on_stopAdbBtn_clicked()
{
    m_adb.kill();
}

void Dialog::on_clearOut_clicked()
{
    ui->outEdit->clear();
}

void Dialog::on_stopAllServerBtn_clicked()
{
    qsc::IDeviceManage::getInstance().disconnectAllDevice();
}

void Dialog::on_refreshGameScriptBtn_clicked()
{
    QString preferred = ui->gameBox->currentText().trimmed();
    if (preferred.isEmpty()) {
        preferred = Config::getInstance().getUserBootConfig().gameScript.trimmed();
    }
    if (preferred.isEmpty()) {
        preferred = QStringLiteral("gameforpeace.json");
    }

    ui->gameBox->blockSignals(true);
    ui->gameBox->clear();
    initializeKeyMapDirectory();
    const QDir userDir(getKeyMapPath());
    const QDir defaultDir(getDefaultKeyMapPath());
    if (!userDir.exists() && !defaultDir.exists()) {
        ui->gameBox->blockSignals(false);
        outLog("keymap directory not find", true);
        return;
    }

    QFileInfoList list = userDir.entryInfoList(QStringList() << "*.json", QDir::Files | QDir::NoSymLinks);
    if (list.isEmpty() && defaultDir.exists()) {
        list = defaultDir.entryInfoList(QStringList() << "*.json", QDir::Files | QDir::NoSymLinks);
    }

    QSet<QString> fileNames;
    for (const QFileInfo &fileInfo : list) {
        if (!fileNames.contains(fileInfo.fileName())) {
            fileNames.insert(fileInfo.fileName());
            ui->gameBox->addItem(fileInfo.fileName());
        }
    }

    int targetIdx = ui->gameBox->findText(preferred);
    if (targetIdx < 0) {
        targetIdx = ui->gameBox->findText(QStringLiteral("gameforpeace.json"));
    }
    if (targetIdx >= 0) {
        ui->gameBox->setCurrentIndex(targetIdx);
    }
    ui->gameBox->blockSignals(false);

    if (!ui->gameBox->currentText().isEmpty()) {
        loadKeymapTuningFromJson();
        if (m_recoilStudio) {
            m_recoilStudio->onActiveKeymapChanged(ui->gameBox->currentText());
        }
    }
}

void Dialog::on_applyScriptBtn_clicked()
{
    auto curSerial = ui->serialBox->currentText().trimmed();
    auto device = qsc::IDeviceManage::getInstance().getDevice(curSerial);
    if (!device) {
        return;
    }

    device->updateScript(getGameScript(ui->gameBox->currentText()));
    if (m_overlayBridge && m_overlayBridge->isConnected()) {
        m_overlayBridge->pushActiveKeymapNow();
    }
}

void Dialog::on_recordScreenCheck_clicked(bool checked)
{
    if (!checked) {
        return;
    }

    QString fileDir(ui->recordPathEdt->text().trimmed());
    if (fileDir.isEmpty()) {
        qWarning() << "please select record save path!!!";
        ui->recordScreenCheck->setChecked(false);
    }
}

void Dialog::on_usbConnectBtn_clicked()
{
    on_stopAllServerBtn_clicked();
    delayMs(200);
    on_updateDevice_clicked();
    delayMs(200);

    int firstUsbDevice = findDeviceFromeSerialBox(false);
    if (-1 == firstUsbDevice) {
        qWarning() << "No use device is found!";
        return;
    }
    ui->serialBox->setCurrentIndex(firstUsbDevice);

    on_startServerBtn_clicked();
}

int Dialog::findDeviceFromeSerialBox(bool wifi)
{
    QString regStr = "\\b(?:(?:25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\\.){3}(?:25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\\:([0-9]|[1-9]\\d|[1-9]\\d{2}|[1-9]\\d{3}|[1-5]\\d{4}|6[0-4]\\d{3}|65[0-4]\\d{2}|655[0-2]\\d|6553[0-5])\\b";
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    QRegExp regIP(regStr);
#else
    QRegularExpression regIP(regStr);
#endif
    for (int i = 0; i < ui->serialBox->count(); ++i) {
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
        bool isWifi = regIP.exactMatch(ui->serialBox->itemText(i));
#else
        bool isWifi = regIP.match(ui->serialBox->itemText(i)).hasMatch();
#endif
        bool found = wifi ? isWifi : !isWifi;
        if (found) {
            return i;
        }
    }

    return -1;
}

void Dialog::on_wifiConnectBtn_clicked()
{
    on_stopAllServerBtn_clicked();
    delayMs(200);

    on_updateDevice_clicked();
    delayMs(200);

    int firstUsbDevice = findDeviceFromeSerialBox(false);
    if (-1 == firstUsbDevice) {
        qWarning() << "No use device is found!";
        return;
    }
    ui->serialBox->setCurrentIndex(firstUsbDevice);

    on_getIPBtn_clicked();
    delayMs(200);

    on_startAdbdBtn_clicked();
    delayMs(1000);

    on_wirelessConnectBtn_clicked();
    delayMs(2000);

    on_updateDevice_clicked();
    delayMs(200);

    int firstWifiDevice = findDeviceFromeSerialBox(true);
    if (-1 == firstWifiDevice) {
        qWarning() << "No wifi device is found!";
        return;
    }
    ui->serialBox->setCurrentIndex(firstWifiDevice);

    on_startServerBtn_clicked();
}

void Dialog::on_connectedPhoneList_itemDoubleClicked(QListWidgetItem *item)
{
    Q_UNUSED(item);
    ui->serialBox->setCurrentIndex(ui->connectedPhoneList->currentRow());
    on_startServerBtn_clicked();
}

void Dialog::on_updateNameBtn_clicked()
{
    if (ui->serialBox->count() != 0) {
        if (ui->userNameEdt->text().isEmpty()) {
            Config::getInstance().setNickName(ui->serialBox->currentText(), "Phone");
        } else {
            Config::getInstance().setNickName(ui->serialBox->currentText(), ui->userNameEdt->text());
        }

        on_updateDevice_clicked();

        qDebug() << "Update OK!";
    } else {
        qWarning() << "No device is connected!";
    }
}

void Dialog::on_useSingleModeCheck_clicked()
{
    if (ui->useSingleModeCheck->isChecked()) {
        ui->rightWidget->hide();
        adjustSize();
    } else {
        ui->rightWidget->show();
        QSize target(1320, 810);
        if (QScreen *screen = QGuiApplication::primaryScreen()) {
            const QRect avail = screen->availableGeometry();
            target.setWidth(qMin(target.width(), avail.width() - 32));
            target.setHeight(qMin(target.height(), avail.height() - 32));
        }
        resize(target);
    }
}

void Dialog::on_serialBox_currentIndexChanged(const QString &arg1)
{
    ui->userNameEdt->setText(Config::getInstance().getNickName(arg1));
    updateConnectionDoctorBadges();
    const QString serial = arg1.trimmed();
    if (!serial.isEmpty() && m_companionInstaller) {
        const bool autoInstall = m_autoInstallCompanionCheck ? m_autoInstallCompanionCheck->isChecked() : false;
        m_companionInstaller->checkDeviceCompanion(serial, autoInstall);
    }
}

quint32 Dialog::getBitRate()
{
    return ui->bitRateEdit->text().trimmed().toUInt() *
            (ui->bitRateBox->currentText() == QString("Mbps") ? 1000000 : 1000);
}

const QString &Dialog::getServerPath()
{
    static QString serverPath;
    if (serverPath.isEmpty()) {
        serverPath = QString::fromLocal8Bit(qgetenv("QTSCRCPY_SERVER_PATH"));
        QFileInfo fileInfo(serverPath);
        if (serverPath.isEmpty() || !fileInfo.isFile()) {
            serverPath = QCoreApplication::applicationDirPath() + "/scrcpy-server";
        }
    }
    return serverPath;
}

void Dialog::on_startAudioBtn_clicked()
{
    if (ui->serialBox->count() == 0) {
        qWarning() << "No device is connected!";
        return;
    }

    m_audioOutput.start(ui->serialBox->currentText(), 28200);
}

void Dialog::on_stopAudioBtn_clicked()
{
    m_audioOutput.stop();
}

void Dialog::on_installSndcpyBtn_clicked()
{
    if (ui->serialBox->count() == 0) {
        qWarning() << "No device is connected!";
        return;
    }
    m_audioOutput.installonly(ui->serialBox->currentText(), 28200);
}

void Dialog::on_autoUpdatecheckBox_toggled(bool checked)
{
    if (checked) {
        m_autoUpdatetimer.start(5000);
    } else {
        m_autoUpdatetimer.stop();
    }
}

void Dialog::loadIpHistory()
{
    QStringList ipList = Config::getInstance().getIpHistory();
    ui->deviceIpEdt->clear();
    ui->deviceIpEdt->addItems(ipList);

    if (ui->deviceIpEdt->lineEdit()) {
        ui->deviceIpEdt->lineEdit()->setFrame(false);
        ui->deviceIpEdt->lineEdit()->setTextMargins(0, 0, 0, 0);
        ui->deviceIpEdt->lineEdit()->setMaxLength(128);
        ui->deviceIpEdt->lineEdit()->setPlaceholderText("192.168.0.1");
    }
}

void Dialog::saveIpHistory(const QString &ip)
{
    if (ip.isEmpty()) {
        return;
    }
    
    Config::getInstance().saveIpHistory(ip);
    
    // 更新ComboBox
    loadIpHistory();
    ui->deviceIpEdt->setCurrentText(ip);
}

void Dialog::showIpEditMenu(const QPoint &pos)
{
    QMenu *menu = ui->deviceIpEdt->lineEdit()->createStandardContextMenu();
    menu->addSeparator();
    
    QAction *clearHistoryAction = new QAction(tr("Clear History"), menu);
    connect(clearHistoryAction, &QAction::triggered, this, [this]() {
        Config::getInstance().clearIpHistory();
        loadIpHistory();
    });
    
    menu->addAction(clearHistoryAction);
    menu->exec(ui->deviceIpEdt->lineEdit()->mapToGlobal(pos));
    delete menu;
}

void Dialog::loadPortHistory()
{
    QStringList portList = Config::getInstance().getPortHistory();
    ui->devicePortEdt->clear();
    ui->devicePortEdt->addItems(portList);

    if (ui->devicePortEdt->lineEdit()) {
        ui->devicePortEdt->lineEdit()->setFrame(false);
        ui->devicePortEdt->lineEdit()->setTextMargins(0, 0, 0, 0);
        ui->devicePortEdt->lineEdit()->setMaxLength(6);
        ui->devicePortEdt->lineEdit()->setPlaceholderText("5555");
    }
}

void Dialog::savePortHistory(const QString &port)
{
    if (port.isEmpty()) {
        return;
    }
    
    Config::getInstance().savePortHistory(port);
    
    // 更新ComboBox
    loadPortHistory();
    ui->devicePortEdt->setCurrentText(port);
}

void Dialog::showPortEditMenu(const QPoint &pos)
{
    QMenu *menu = ui->devicePortEdt->lineEdit()->createStandardContextMenu();
    menu->addSeparator();
    
    QAction *clearHistoryAction = new QAction(tr("Clear History"), menu);
    connect(clearHistoryAction, &QAction::triggered, this, [this]() {
        Config::getInstance().clearPortHistory();
        loadPortHistory();
    });
    
    menu->addAction(clearHistoryAction);
    menu->exec(ui->devicePortEdt->lineEdit()->mapToGlobal(pos));
    delete menu;
}


void Dialog::on_codecModeBox_currentIndexChanged(int index)
{
    // Block signals while updating bitrate to avoid recursive calls
    ui->bitRateEdit->blockSignals(true);
    ui->bitRateBox->blockSignals(true);

    const EncoderPreset *preset = nullptr;
    if (index > 0) {
        preset = &EncoderPresetRegistry::all().at(index - 1);
    }

    if (index == 0) {
        // Default: restore previous settings
        if (m_prevBitRate == 0) {
            ui->bitRateEdit->setText("2");
            ui->bitRateBox->setCurrentText("Mbps");
        } else if (m_prevBitRate % 1000000 == 0) {
            ui->bitRateEdit->setText(QString::number(m_prevBitRate / 1000000));
            ui->bitRateBox->setCurrentText("Mbps");
        } else {
            ui->bitRateEdit->setText(QString::number(m_prevBitRate / 1000));
            ui->bitRateBox->setCurrentText("Kbps");
        }
        // Restore previous max size
        ui->maxSizeBox->setCurrentIndex(m_prevMaxSizeIndex);
    } else {
        // Preset mode: save current settings for Default-mode restoration
        m_prevBitRate = getBitRate();
        m_prevMaxSizeIndex = ui->maxSizeBox->currentIndex();

        // Sync bitrate & maxSize to match the saved encoder tier
        UserBootConfig config = Config::getInstance().getUserBootConfig();
        int level = config.presetLevel;
        quint32 bitrate = preset->levelBitRate(level);
        if (bitrate > 0) {
            if (bitrate % 1000000 == 0) {
                ui->bitRateEdit->setText(QString::number(bitrate / 1000000));
                ui->bitRateBox->setCurrentText("Mbps");
            } else {
                ui->bitRateEdit->setText(QString::number(bitrate / 1000));
                ui->bitRateBox->setCurrentText("Kbps");
            }
        }
        int maxSizeIdx = preset->levelMaxSizeIndex(level);
        if (maxSizeIdx >= 0) {
            ui->maxSizeBox->setCurrentIndex(maxSizeIdx);
        }
    }

    // Show the encoder settings button only for presets with adjustable tiers
    ui->presetConfigBtn->setVisible(preset && preset->levelCount() >= 2);

    ui->bitRateEdit->blockSignals(false);
    ui->bitRateBox->blockSignals(false);
}

void Dialog::on_presetConfigBtn_clicked()
{
    const int codecModeIndex = ui->codecModeBox->currentIndex();
    if (codecModeIndex <= 0) {
        return;
    }
    const EncoderPreset &preset = EncoderPresetRegistry::all().at(codecModeIndex - 1);

    // (Re)create the dialog when the selected preset changes.
    if (!m_presetDialog || m_presetDialog->presetId() != preset.id) {
        m_presetDialog = new PresetConfigDialog(preset, this);
        // Only restore the saved tier on first creation — subsequent opens
        // preserve the user's last selection in the dialog.
        UserBootConfig bootConfig = Config::getInstance().getUserBootConfig();
        m_presetDialog->setLevel(bootConfig.presetLevel);

        // Sync bitrate & maxSize UI in real-time as the user switches tiers.
        connect(m_presetDialog.data(), &PresetConfigDialog::levelChanged,
                this, &Dialog::syncPresetLevelToUi);
    }

    m_presetDialog->exec();

    // Sync after dialog closes — covers the case where the initial tier was
    // restored via setLevel() above and no levelChanged signal fired.
    syncPresetLevelToUi();
}

void Dialog::syncPresetLevelToUi()
{
    const int codecModeIndex = ui->codecModeBox->currentIndex();
    if (codecModeIndex <= 0 || !m_presetDialog) {
        return;
    }
    const EncoderPreset &preset = EncoderPresetRegistry::all().at(codecModeIndex - 1);
    int level = m_presetDialog->selectedLevel();

    // Update bitrate
    quint32 bitrate = preset.levelBitRate(level);
    if (bitrate > 0) {
        ui->bitRateEdit->blockSignals(true);
        ui->bitRateBox->blockSignals(true);
        if (bitrate % 1000000 == 0) {
            ui->bitRateEdit->setText(QString::number(bitrate / 1000000));
            ui->bitRateBox->setCurrentText("Mbps");
        } else {
            ui->bitRateEdit->setText(QString::number(bitrate / 1000));
            ui->bitRateBox->setCurrentText("Kbps");
        }
        ui->bitRateEdit->blockSignals(false);
        ui->bitRateBox->blockSignals(false);
    }

    // Update max size (only when the tier prescribes one)
    int maxSizeIdx = preset.levelMaxSizeIndex(level);
    if (maxSizeIdx >= 0) {
        ui->maxSizeBox->setCurrentIndex(maxSizeIdx);
    }
}

QWidget *Dialog::createStudioHeaderUi()
{
    auto *bar = new QFrame(ui->rightWidget);
    bar->setObjectName(QStringLiteral("studioHeaderBar"));
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(14, 9, 14, 9);
    layout->setSpacing(10);

    auto *logoLbl = new QLabel(bar);
    QPixmap logoPix(QStringLiteral(":/image/tray/logo.png"));
    if (!logoPix.isNull()) {
        logoLbl->setPixmap(logoPix.scaled(36, 36, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    logoLbl->setFixedSize(38, 38);
    layout->addWidget(logoLbl);

    auto *brandCol = new QVBoxLayout();
    brandCol->setSpacing(2);
    auto *titleRow = new QHBoxLayout();
    titleRow->setSpacing(8);
    auto *titleLbl = new QLabel(QStringLiteral("QtScrcpy Plus"), bar);
    titleLbl->setProperty("role", "title");
    auto *verBadge = new QLabel(QStringLiteral("v%1 • by xDiego1st").arg(QCoreApplication::applicationVersion()), bar);
    verBadge->setProperty("role", "badge");
    titleRow->addWidget(titleLbl);
    titleRow->addWidget(verBadge);
    titleRow->addStretch();
    auto *subLbl = new QLabel(QStringLiteral("Low-Latency Android Gaming Mirror • Mouse Macro • Live Companion HUD"), bar);
    subLbl->setProperty("role", "subtitle");
    brandCol->addLayout(titleRow);
    brandCol->addWidget(subLbl);
    layout->addLayout(brandCol, 1);

    m_headerRecoilBtn = new QPushButton(QStringLiteral("⚡ Mouse Macro: STANDBY"), bar);
    m_headerRecoilBtn->setProperty("btnRole", "chip");
    m_headerRecoilBtn->setToolTip(QStringLiteral("Klik untuk langsung membuka tab Mouse Macro."));
    connect(m_headerRecoilBtn, &QPushButton::clicked, this, [this]() { openNrtuiStudio(false); });
    layout->addWidget(m_headerRecoilBtn);

    auto *aboutBtn = new QPushButton(QStringLiteral("About"), bar);
    aboutBtn->setProperty("btnRole", "chip");
    aboutBtn->setToolTip(QStringLiteral("Tentang QtScrcpy Plus & Cek Pembaruan GitHub."));
    connect(aboutBtn, &QPushButton::clicked, this, &Dialog::showAboutAndUpdateDialog);
    layout->addWidget(aboutBtn);

    return bar;
}

void Dialog::polishAndReflowLayouts()
{
    // 1. Clean consistent Indonesian studio labels across Left Sidebar
    ui->simpleGroupBox->setTitle(QStringLiteral("Koneksi Cepat"));
    ui->usbGroupBox->setTitle(QStringLiteral("Perangkat USB"));
    ui->wirelessGroupBox->setTitle(QStringLiteral("Koneksi Wi-Fi"));
    ui->adbGroupBox->setTitle(QStringLiteral("Konsol Perintah ADB Kustom"));

    ui->usbConnectBtn->setText(QStringLiteral("⚡ Koneksi USB"));
    ui->wifiConnectBtn->setText(QStringLiteral("📶 Koneksi Wi-Fi"));
    ui->label_10->setText(QStringLiteral("Perangkat Terdeteksi (Klik 2× untuk Mirror):"));
    ui->label_10->setProperty("role", "hint");

    ui->label_2->setText(QStringLiteral("Serial:"));
    ui->label_9->setText(QStringLiteral("Alias:"));
    ui->userNameEdt->setPlaceholderText(QStringLiteral("Nama alias HP..."));
    ui->updateNameBtn->setText(QStringLiteral("Simpan"));
    ui->updateNameBtn->setMinimumWidth(68);
    ui->updateDevice->setText(QStringLiteral("↻ Refresh"));
    ui->updateDevice->setMinimumWidth(84);
    ui->startServerBtn->setText(QStringLiteral("▶ Start Mirror"));
    ui->stopServerBtn->setText(QStringLiteral("■ Stop"));
    ui->getIPBtn->setText(QStringLiteral("Ambil IP"));
    ui->startAdbdBtn->setText(QStringLiteral("Buka ADBD"));
    ui->stopAllServerBtn->setText(QStringLiteral("Stop Semua"));

    ui->installSndcpyBtn->setText(QStringLiteral("⬇ Install Audio (sndcpy)"));
    ui->startAudioBtn->setText(QStringLiteral("▶ Start Audio"));
    ui->stopAudioBtn->setText(QStringLiteral("■ Stop Audio"));

    ui->wirelessConnectBtn->setText(QStringLiteral("Hubungkan Wi-Fi"));
    ui->wirelessDisConnectBtn->setText(QStringLiteral("Putuskan"));

    // 2. Reflow Koneksi Cepat (USB primary left, Wi-Fi right, sleek device list)
    if (ui->verticalLayout_4) {
        ui->verticalLayout_4->setContentsMargins(10, 14, 10, 10);
        ui->verticalLayout_4->setSpacing(8);
    }
    if (ui->horizontalLayout_9) {
        ui->horizontalLayout_9->removeWidget(ui->wifiConnectBtn);
        ui->horizontalLayout_9->removeWidget(ui->usbConnectBtn);
        ui->horizontalLayout_9->setSpacing(8);
        ui->horizontalLayout_9->addWidget(ui->usbConnectBtn, 1);
        ui->horizontalLayout_9->addWidget(ui->wifiConnectBtn, 1);
    }
    ui->connectedPhoneList->setMinimumHeight(80);
    ui->connectedPhoneList->setMaximumHeight(130);

    // 3. Reflow Perangkat USB cleanly (Serial+Refresh, Alias+Simpan, Start/Stop, 3-col Utility)
    if (ui->usbGroupBox) {
        ui->label_2->setParent(ui->usbGroupBox);
        ui->serialBox->setParent(ui->usbGroupBox);
        ui->updateDevice->setParent(ui->usbGroupBox);
        ui->label_9->setParent(ui->usbGroupBox);
        ui->userNameEdt->setParent(ui->usbGroupBox);
        ui->updateNameBtn->setParent(ui->usbGroupBox);
        ui->startServerBtn->setParent(ui->usbGroupBox);
        ui->stopServerBtn->setParent(ui->usbGroupBox);
        ui->getIPBtn->setParent(ui->usbGroupBox);
        ui->startAdbdBtn->setParent(ui->usbGroupBox);
        ui->stopAllServerBtn->setParent(ui->usbGroupBox);
        if (ui->usbWidget1) ui->usbWidget1->hide();
        if (ui->usbWidget2) ui->usbWidget2->hide();
        if (ui->usbGroupBox->layout()) {
            delete ui->usbGroupBox->layout();
        }

        auto *usbVBox = new QVBoxLayout(ui->usbGroupBox);
        usbVBox->setContentsMargins(10, 14, 10, 10);
        usbVBox->setSpacing(8);

        auto *serialRow = new QHBoxLayout();
        serialRow->setSpacing(6);
        serialRow->addWidget(ui->label_2, 0);
        ui->serialBox->setMinimumWidth(140);
        serialRow->addWidget(ui->serialBox, 1);
        serialRow->addWidget(ui->updateDevice, 0);
        usbVBox->addLayout(serialRow);

        auto *aliasRow = new QHBoxLayout();
        aliasRow->setSpacing(6);
        aliasRow->addWidget(ui->label_9, 0);
        aliasRow->addWidget(ui->userNameEdt, 1);
        aliasRow->addWidget(ui->updateNameBtn, 0);
        usbVBox->addLayout(aliasRow);

        auto *actionRow = new QHBoxLayout();
        actionRow->setSpacing(8);
        ui->startServerBtn->setMinimumHeight(34);
        ui->stopServerBtn->setMinimumHeight(34);
        actionRow->addWidget(ui->startServerBtn, 3);
        actionRow->addWidget(ui->stopServerBtn, 2);
        usbVBox->addLayout(actionRow);

        auto *utilRow = new QHBoxLayout();
        utilRow->setSpacing(6);
        utilRow->addWidget(ui->getIPBtn, 1);
        utilRow->addWidget(ui->startAdbdBtn, 1);
        utilRow->addWidget(ui->stopAllServerBtn, 1);
        usbVBox->addLayout(utilRow);
    }

    // 4. Reflow Koneksi Wi-Fi (spacious IP:Port row + Connect/Disconnect row)
    if (ui->wirelessGroupBox && ui->horizontalLayout) {
        ui->horizontalLayout->removeWidget(ui->deviceIpEdt);
        ui->horizontalLayout->removeWidget(ui->label);
        ui->horizontalLayout->removeWidget(ui->devicePortEdt);
        ui->horizontalLayout->removeWidget(ui->wirelessConnectBtn);
        ui->horizontalLayout->removeWidget(ui->wirelessDisConnectBtn);
        delete ui->wirelessGroupBox->layout();

        auto *wifiVBox = new QVBoxLayout(ui->wirelessGroupBox);
        wifiVBox->setContentsMargins(10, 14, 10, 10);
        wifiVBox->setSpacing(8);

        auto *ipRow = new QHBoxLayout();
        ipRow->setSpacing(6);
        auto *ipLbl = new QLabel(QStringLiteral("IP:"), ui->wirelessGroupBox);
        ui->devicePortEdt->setMinimumWidth(76);
        ui->devicePortEdt->setMaximumWidth(92);
        ipRow->addWidget(ipLbl, 0);
        ipRow->addWidget(ui->deviceIpEdt, 3);
        ipRow->addWidget(ui->label, 0);
        ipRow->addWidget(ui->devicePortEdt, 1);

        auto *btnRow = new QHBoxLayout();
        btnRow->setSpacing(8);
        btnRow->addWidget(ui->wirelessConnectBtn, 3);
        btnRow->addWidget(ui->wirelessDisConnectBtn, 2);

        wifiVBox->addLayout(ipRow);
        wifiVBox->addLayout(btnRow);
    }

    // 5. ADB custom command bar styling (mounted in Tab 6 Advanced)
    if (auto *adbLayout = ui->adbGroupBox->layout()) {
        adbLayout->setContentsMargins(12, 16, 12, 12);
        adbLayout->setSpacing(8);
    }
    ui->label_7->setText(QStringLiteral("Perintah ADB:"));
    ui->adbCommandBtn->setText(QStringLiteral("Jalankan"));
    ui->adbCommandBtn->setProperty("btnRole", "primary");
    ui->stopAdbBtn->setText(QStringLiteral("Hentikan"));
}

void Dialog::initGeneralTab(QWidget *parent)
{
    auto *outer = new QVBoxLayout(parent);
    outer->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea(parent);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget(scroll);
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(6, 6, 8, 12);
    root->setSpacing(12);

    // === CARD 1: QUICK PRESETS & THEME ===
    auto *presetBox = new QGroupBox(QStringLiteral("Preset Cepat & Tema Tampilan"), content);
    auto *presetLay = new QVBoxLayout(presetBox);
    presetLay->setContentsMargins(14, 16, 14, 12);
    presetLay->setSpacing(10);

    auto *presetRow = new QHBoxLayout();
    presetRow->setSpacing(10);
    auto *phonePresetBtn = new QPushButton(QStringLiteral("⚡ Mode Layar HP (0-Latency 100 Kbps)"), presetBox);
    phonePresetBtn->setProperty("btnRole", "primary");
    phonePresetBtn->setToolTip(QStringLiteral(
        "<b>Preset Realtime 0-Latency (Default Gaming Layar HP)</b><br/>"
        "Setel otomatis: <b>1280 Touch-Grid • 100 Kbps • 30 FPS • VideoToolbox+Metal • Show FPS OFF</b>."));
    connect(phonePresetBtn, &QPushButton::clicked, this, &Dialog::applyUltraSmoothPhonePreset);

    auto *hdPresetBtn = new QPushButton(QStringLiteral("🖥 Mode HD 1080p (4 Mbps • 60 FPS)"), presetBox);
    hdPresetBtn->setToolTip(QStringLiteral(
        "<b>Preset HD Mirror (Tampilan Tajam di Layar MacBook)</b><br/>"
        "Setel otomatis: <b>1080p • 4 Mbps • 60 FPS • VideoToolbox+Metal</b>."));
    connect(hdPresetBtn, &QPushButton::clicked, this, &Dialog::applyHdMirrorPreset);

    presetRow->addWidget(phonePresetBtn, 1);
    presetRow->addWidget(hdPresetBtn, 1);
    presetLay->addLayout(presetRow);

    auto *themeRow = new QHBoxLayout();
    themeRow->setSpacing(10);
    themeRow->addWidget(new QLabel(QStringLiteral("Tema Tampilan:"), presetBox), 0);
    m_themeBox = new QComboBox(presetBox);
    m_themeBox->addItems(ThemeManager::themeNames());
    m_themeBox->setCurrentIndex(ThemeManager::savedThemeIndex());
    m_themeBox->setMinimumWidth(210);
    m_themeBox->setToolTip(QStringLiteral(
        "<b>Pilih Tema QtScrcpy Plus</b><br/>Ganti palet warna seluruh aplikasi secara instan (tersimpan otomatis)."));
    connect(m_themeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [](int idx) {
        ThemeManager::saveThemeIndex(idx);
        ThemeManager::applyTheme(idx);
    });
    themeRow->addWidget(m_themeBox, 0);
    auto *themeHint = new QLabel(QStringLiteral("Default aktif: QtScrcpy Plus (Cyber Cyan) • 1280 / 100 Kbps / VideoToolbox+Metal"), presetBox);
    themeHint->setProperty("role", "hint");
    themeHint->setWordWrap(true);
    themeRow->addWidget(themeHint, 1);
    presetLay->addLayout(themeRow);
    root->addWidget(presetBox);

    // === CARD 2: SESSION BEHAVIOR & AUTO-START APP ===
    auto *sessionBox = new QGroupBox(QStringLiteral("Perilaku Sesi & Aplikasi Awal"), content);
    auto *sessionLay = new QVBoxLayout(sessionBox);
    sessionLay->setContentsMargins(14, 16, 14, 12);
    sessionLay->setSpacing(10);

    auto *chkGrid = new QGridLayout();
    chkGrid->setHorizontalSpacing(18);
    chkGrid->setVerticalSpacing(8);
    ui->useReverseCheck->setParent(sessionBox);
    ui->useReverseCheck->setText(QStringLiteral("Reverse Connection (ADB Reverse)"));
    ui->showToolbar->setParent(sessionBox);
    ui->showToolbar->setText(QStringLiteral("Tampilkan Toolbar Samping Mirror"));
    ui->stayAwakeCheck->setParent(sessionBox);
    ui->stayAwakeCheck->setText(QStringLiteral("Stay Awake (Cegah Layar HP Tidur)"));
    ui->closeScreenCheck->setParent(sessionBox);
    ui->closeScreenCheck->setText(QStringLiteral("Matikan Layar Fisik HP Otomatis"));
    if (m_keepActiveCheck) {
        m_keepActiveCheck->setParent(sessionBox);
        m_keepActiveCheck->setText(QStringLiteral("Keep Device Active"));
    }
    ui->quitOnCloseCheck->setParent(sessionBox);
    ui->quitOnCloseCheck->setText(QStringLiteral("Keluar Aplikasi Saat Jendela Ditutup"));

    chkGrid->addWidget(ui->useReverseCheck, 0, 0);
    chkGrid->addWidget(ui->showToolbar, 0, 1);
    chkGrid->addWidget(ui->stayAwakeCheck, 1, 0);
    chkGrid->addWidget(ui->closeScreenCheck, 1, 1);
    if (m_keepActiveCheck) {
        chkGrid->addWidget(m_keepActiveCheck, 2, 0);
    }
    chkGrid->addWidget(ui->quitOnCloseCheck, 2, 1);
    sessionLay->addLayout(chkGrid);

    if (m_startAppRowWidget) {
        auto *appRow = new QHBoxLayout();
        appRow->setSpacing(8);
        appRow->addWidget(new QLabel(QStringLiteral("Auto-Start App HP:"), sessionBox), 0);
        m_startAppRowWidget->setParent(sessionBox);
        appRow->addWidget(m_startAppRowWidget, 1);
        sessionLay->addLayout(appRow);
    }
    root->addWidget(sessionBox);

    // === CARD 3: AUDIO FORWARDING (SNDCPY) ===
    auto *audioBox = new QGroupBox(QStringLiteral("Audio Forwarding (sndcpy)"), content);
    auto *audioLay = new QVBoxLayout(audioBox);
    audioLay->setContentsMargins(14, 16, 14, 12);
    audioLay->setSpacing(8);
    if (ui->usbWidget3) {
        ui->usbWidget3->setParent(audioBox);
        if (ui->horizontalLayout_12) {
            ui->horizontalLayout_12->setContentsMargins(0, 0, 0, 0);
            ui->horizontalLayout_12->setSpacing(8);
        }
        audioLay->addWidget(ui->usbWidget3);
    }
    auto *audioHint = new QLabel(QStringLiteral("Teruskan audio HP Android ke speaker/headset Mac melalui sndcpy (port 28200)."), audioBox);
    audioHint->setProperty("role", "hint");
    audioLay->addWidget(audioHint);
    root->addWidget(audioBox);

    // === CARD 4: SCREEN RECORDING ===
    auto *recBox = new QGroupBox(QStringLiteral("Perekaman Layar (Screen Recording)"), content);
    auto *recLay = new QVBoxLayout(recBox);
    recLay->setContentsMargins(14, 16, 14, 12);
    recLay->setSpacing(8);

    auto *recTop = new QHBoxLayout();
    recTop->setSpacing(14);
    ui->recordScreenCheck->setParent(recBox);
    ui->recordScreenCheck->setText(QStringLiteral("Rekam Layar ke File"));
    ui->notDisplayCheck->setParent(recBox);
    ui->notDisplayCheck->setText(QStringLiteral("Rekam di Background (Tanpa Video)"));
    ui->label_6->setParent(recBox);
    ui->label_6->setText(QStringLiteral("Format:"));
    ui->formatBox->setParent(recBox);
    ui->formatBox->setMinimumWidth(82);
    recTop->addWidget(ui->recordScreenCheck);
    recTop->addWidget(ui->notDisplayCheck);
    recTop->addStretch();
    recTop->addWidget(ui->label_6);
    recTop->addWidget(ui->formatBox);
    recLay->addLayout(recTop);

    auto *recPathRow = new QHBoxLayout();
    recPathRow->setSpacing(8);
    ui->label_5->setParent(recBox);
    ui->label_5->setText(QStringLiteral("Folder Simpan:"));
    ui->recordPathEdt->setParent(recBox);
    ui->recordPathEdt->setPlaceholderText(QStringLiteral("Pilih folder tujuan rekaman..."));
    ui->selectRecordPathBtn->setParent(recBox);
    ui->selectRecordPathBtn->setText(QStringLiteral("Pilih Folder..."));
    recPathRow->addWidget(ui->label_5, 0);
    recPathRow->addWidget(ui->recordPathEdt, 1);
    recPathRow->addWidget(ui->selectRecordPathBtn, 0);
    recLay->addLayout(recPathRow);
    root->addWidget(recBox);

    root->addStretch();
    scroll->setWidget(content);
    outer->addWidget(scroll);
}

void Dialog::initDisplayTab(QWidget *parent)
{
    auto *outer = new QVBoxLayout(parent);
    outer->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea(parent);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget(scroll);
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(6, 6, 8, 12);
    root->setSpacing(12);

    // === CARD 1: STREAM QUALITY & HARDWARE DECODER ===
    auto *streamBox = new QGroupBox(QStringLiteral("Kualitas Video & Hardware Decoder"), content);
    auto *streamGrid = new QGridLayout(streamBox);
    streamGrid->setContentsMargins(14, 16, 14, 14);
    streamGrid->setHorizontalSpacing(12);
    streamGrid->setVerticalSpacing(10);

    ui->videoSourceLabel->setParent(streamBox);
    ui->videoSourceLabel->setText(QStringLiteral("Sumber Video:"));
    ui->videoSourceBox->setParent(streamBox);
    ui->cameraFacingLabel->setParent(streamBox);
    ui->cameraFacingLabel->setText(QStringLiteral("Kamera:"));
    ui->cameraFacingBox->setParent(streamBox);
    ui->refreshCameraBtn->setParent(streamBox);
    ui->refreshCameraBtn->setText(QStringLiteral("↻ Refresh"));

    auto *camRow = new QHBoxLayout();
    camRow->setSpacing(6);
    camRow->addWidget(ui->cameraFacingBox, 1);
    camRow->addWidget(ui->refreshCameraBtn, 0);

    streamGrid->addWidget(ui->videoSourceLabel, 0, 0);
    streamGrid->addWidget(ui->videoSourceBox, 0, 1);
    streamGrid->addWidget(ui->cameraFacingLabel, 0, 2);
    streamGrid->addLayout(camRow, 0, 3);

    ui->label_4->setParent(streamBox);
    ui->label_4->setText(QStringLiteral("Resolusi Maks:"));
    ui->maxSizeBox->setParent(streamBox);
    ui->label_3->setParent(streamBox);
    ui->label_3->setText(QStringLiteral("Bit Rate:"));
    ui->bitRateEdit->setParent(streamBox);
    ui->bitRateBox->setParent(streamBox);

    auto *brRow = new QHBoxLayout();
    brRow->setSpacing(6);
    brRow->addWidget(ui->bitRateEdit, 1);
    brRow->addWidget(ui->bitRateBox, 0);

    streamGrid->addWidget(ui->label_4, 1, 0);
    streamGrid->addWidget(ui->maxSizeBox, 1, 1);
    streamGrid->addWidget(ui->label_3, 1, 2);
    streamGrid->addLayout(brRow, 1, 3);

    ui->decodeModeLabel->setParent(streamBox);
    ui->decodeModeLabel->setText(QStringLiteral("Decode Mode:"));
    ui->decodeModeBox->setParent(streamBox);
    streamGrid->addWidget(ui->decodeModeLabel, 2, 0);
    streamGrid->addWidget(ui->decodeModeBox, 2, 1, 1, 3);

    ui->label_codecMode->setParent(streamBox);
    ui->label_codecMode->setText(QStringLiteral("Encoder Preset:"));
    ui->codecModeBox->setParent(streamBox);
    ui->presetConfigBtn->setParent(streamBox);
    ui->label_8->setParent(streamBox);
    ui->label_8->setText(QStringLiteral("Kunci Orientasi:"));
    ui->lockOrientationBox->setParent(streamBox);

    auto *codecRow = new QHBoxLayout();
    codecRow->setSpacing(6);
    codecRow->addWidget(ui->codecModeBox, 1);
    codecRow->addWidget(ui->presetConfigBtn, 0);

    streamGrid->addWidget(ui->label_codecMode, 3, 0);
    streamGrid->addLayout(codecRow, 3, 1);
    streamGrid->addWidget(ui->label_8, 3, 2);
    streamGrid->addWidget(ui->lockOrientationBox, 3, 3);
    root->addWidget(streamBox);

    // === CARD 2: MIRROR WINDOW OPTIONS ===
    auto *winBox = new QGroupBox(QStringLiteral("Opsi Jendela Mirror"), content);
    auto *winRow = new QHBoxLayout(winBox);
    winRow->setContentsMargins(14, 16, 14, 12);
    winRow->setSpacing(20);
    ui->fpsCheck->setParent(winBox);
    ui->fpsCheck->setText(QStringLiteral("Tampilkan Overlay FPS"));
    ui->alwaysTopCheck->setParent(winBox);
    ui->alwaysTopCheck->setText(QStringLiteral("Always on Top (Selalu di Atas)"));
    ui->framelessCheck->setParent(winBox);
    ui->framelessCheck->setText(QStringLiteral("Frameless (Tanpa Bingkai)"));
    winRow->addWidget(ui->fpsCheck);
    winRow->addWidget(ui->alwaysTopCheck);
    winRow->addWidget(ui->framelessCheck);
    winRow->addStretch();
    root->addWidget(winBox);

    // === CARD 3: ADVANCED / VIRTUAL DISPLAY ===
    if (m_advancedDisplayGroup) {
        m_advancedDisplayGroup->setParent(content);
        m_advancedDisplayGroup->setTitle(QStringLiteral("Advanced & Virtual Display (Android 10+)"));
        root->addWidget(m_advancedDisplayGroup);
    }

    root->addStretch();
    scroll->setWidget(content);
    outer->addWidget(scroll);
}

void Dialog::initKeymapTab(QWidget *parent)
{
    auto *outerLayout = new QVBoxLayout(parent);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea(parent);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget(scroll);
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(6, 6, 8, 12);
    root->setSpacing(12);

    auto makeSpin = [](QWidget *p, double minV, double maxV, double stepV, int decimals) {
        auto *sp = new QDoubleSpinBox(p);
        sp->setRange(minV, maxV);
        sp->setSingleStep(stepV);
        sp->setDecimals(decimals);
        return sp;
    };

    // === CARD 1: ACTIVE KEYMAP PROFILE BAR ===
    auto *profileBox = new QGroupBox(QStringLiteral("Profil Keymap Aktif"), content);
    auto *profileLay = new QHBoxLayout(profileBox);
    profileLay->setContentsMargins(14, 16, 14, 12);
    profileLay->setSpacing(8);

    ui->gameBox->setParent(profileBox);
    ui->gameBox->setMinimumWidth(190);
    ui->refreshGameScriptBtn->setParent(profileBox);
    ui->refreshGameScriptBtn->setText(QStringLiteral("↻ Refresh"));
    ui->applyScriptBtn->setParent(profileBox);
    ui->applyScriptBtn->setText(QStringLiteral("✓ Terapkan Sekarang"));
    ui->applyScriptBtn->setProperty("btnRole", "success");

    auto *openKmFolderBtn = new QPushButton(QStringLiteral("Buka Folder"), profileBox);
    connect(openKmFolderBtn, &QPushButton::clicked, this, [this]() {
        openUserDirectory(getKeyMapPath());
    });

    m_keymapFileBadge = new QLabel(QStringLiteral("Aktif: -"), profileBox);
    m_keymapFileBadge->setProperty("role", "badge");

    profileLay->addWidget(new QLabel(QStringLiteral("Profil JSON:"), profileBox), 0);
    profileLay->addWidget(ui->gameBox, 1);
    profileLay->addWidget(ui->refreshGameScriptBtn, 0);
    profileLay->addWidget(ui->applyScriptBtn, 0);
    profileLay->addWidget(openKmFolderBtn, 0);
    profileLay->addWidget(m_keymapFileBadge, 0);
    root->addWidget(profileBox);

    // === CARD 2: REDESIGNED KEYMAP BUTTON MANAGER + INTERACTIVE 16:9 PHONE SCREEN RADAR ===
    auto *nodeMgrBox = new QGroupBox(
        QStringLiteral("Manajer Tombol Keymap & Interactive 16:9 Screen Radar"), content);
    auto *nodeMgrLayout = new QVBoxLayout(nodeMgrBox);
    nodeMgrLayout->setContentsMargins(14, 16, 14, 14);
    nodeMgrLayout->setSpacing(10);

    // Toolbar: Count badge + Instant search + Type filter
    auto *filterBar = new QHBoxLayout();
    filterBar->setSpacing(8);
    m_kmCountBadge = new QLabel(QStringLiteral("0 Tombol"), nodeMgrBox);
    m_kmCountBadge->setProperty("role", "badge");

    m_kmSearchEdit = new QLineEdit(nodeMgrBox);
    m_kmSearchEdit->setPlaceholderText(QStringLiteral("Cari fungsi atau tombol (mis. Tembak, LMB, Key_Y, Reload)..."));
    m_kmSearchEdit->setClearButtonEnabled(true);
    connect(m_kmSearchEdit, &QLineEdit::textChanged, this, &Dialog::refreshKeymapNodesTable);

    m_kmFilterTypeBox = new QComboBox(nodeMgrBox);
    m_kmFilterTypeBox->addItem(QStringLiteral("Semua Tipe"), QStringLiteral("ALL"));
    m_kmFilterTypeBox->addItem(QStringLiteral("● Tap"), QStringLiteral("CLICK"));
    m_kmFilterTypeBox->addItem(QStringLiteral("◎ 2× Tap"), QStringLiteral("DOUBLE"));
    m_kmFilterTypeBox->addItem(QStringLiteral("↗ Swipe / Drag"), QStringLiteral("DRAG"));
    m_kmFilterTypeBox->addItem(QStringLiteral("⇄ Toggle Kursor"), QStringLiteral("SWITCH"));
    m_kmFilterTypeBox->setMinimumWidth(145);
    connect(m_kmFilterTypeBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &Dialog::refreshKeymapNodesTable);

    filterBar->addWidget(m_kmCountBadge, 0);
    filterBar->addWidget(m_kmSearchEdit, 1);
    filterBar->addWidget(m_kmFilterTypeBox, 0);
    nodeMgrLayout->addLayout(filterBar);

    // Side-by-side Studio Table + Interactive 16:9 Screen Radar
    auto *splitRow = new QHBoxLayout();
    splitRow->setSpacing(12);

    m_keymapNodesTable = new QTableWidget(0, 4, nodeMgrBox);
    m_keymapNodesTable->setHorizontalHeaderLabels({
        QStringLiteral("Fungsi / Aksi"), QStringLiteral("Tombol"), QStringLiteral("Tipe"), QStringLiteral("Koordinat")
    });
    m_keymapNodesTable->verticalHeader()->setVisible(false);
    m_keymapNodesTable->verticalHeader()->setDefaultSectionSize(32);
    m_keymapNodesTable->setAlternatingRowColors(true);
    m_keymapNodesTable->setShowGrid(false);
    m_keymapNodesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_keymapNodesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_keymapNodesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_keymapNodesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_keymapNodesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_keymapNodesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_keymapNodesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_keymapNodesTable->setMinimumHeight(235);
    m_keymapNodesTable->setMaximumHeight(290);

    m_keymapRadar = new KeymapRadarWidget(nodeMgrBox);
    m_keymapRadar->setMinimumWidth(330);
    m_keymapRadar->setMaximumWidth(420);

    splitRow->addWidget(m_keymapNodesTable, 3);
    splitRow->addWidget(m_keymapRadar, 2);
    nodeMgrLayout->addLayout(splitRow);

    // Structured Inspector Card below Table & Radar
    auto *inspectorCard = new QFrame(nodeMgrBox);
    inspectorCard->setProperty("card", true);
    auto *inspLayout = new QVBoxLayout(inspectorCard);
    inspLayout->setContentsMargins(12, 10, 12, 10);
    inspLayout->setSpacing(8);

    auto *nodeFormGrid = new QGridLayout();
    nodeFormGrid->setHorizontalSpacing(10);
    nodeFormGrid->setVerticalSpacing(8);

    m_kmNodeCommentEdit = new QLineEdit(inspectorCard);
    m_kmNodeCommentEdit->setPlaceholderText(QStringLiteral("Contoh: Tembak / Reload / Granat / Scope"));

    m_kmNodeTypeBox = new QComboBox(inspectorCard);
    m_kmNodeTypeBox->addItem(QStringLiteral("● Tap (KMT_CLICK)"), QStringLiteral("CLICK"));
    m_kmNodeTypeBox->addItem(QStringLiteral("◎ Double Tap (KMT_CLICK_TWICE)"), QStringLiteral("DOUBLE"));
    m_kmNodeTypeBox->addItem(QStringLiteral("↗ Swipe / Drag (KMT_DRAG)"), QStringLiteral("DRAG"));
    m_kmNodeTypeBox->addItem(QStringLiteral("⇄ Toggle Kursor (switchMap)"), QStringLiteral("SWITCH"));

    m_kmNodeKeyBtn = new UniversalInput::KeyCaptureButton(
        UniversalInput::KeyCaptureButton::KeymapNameMode, true, inspectorCard);
    m_kmNodeKeyBtn->setValue(QStringLiteral("Key_F"));

    m_kmNodeXSpin = makeSpin(inspectorCard, 0.01, 0.99, 0.005, 3);
    m_kmNodeXSpin->setValue(0.500);
    m_kmNodeYSpin = makeSpin(inspectorCard, 0.01, 0.99, 0.005, 3);
    m_kmNodeYSpin->setValue(0.500);

    nodeFormGrid->addWidget(new QLabel(QStringLiteral("Nama Fungsi:"), inspectorCard), 0, 0);
    nodeFormGrid->addWidget(m_kmNodeCommentEdit, 0, 1);
    nodeFormGrid->addWidget(new QLabel(QStringLiteral("Tipe Aksi:"), inspectorCard), 0, 2);
    nodeFormGrid->addWidget(m_kmNodeTypeBox, 0, 3);

    nodeFormGrid->addWidget(new QLabel(QStringLiteral("Tombol (Rekam):"), inspectorCard), 1, 0);
    nodeFormGrid->addWidget(m_kmNodeKeyBtn, 1, 1);
    nodeFormGrid->addWidget(new QLabel(QStringLiteral("Posisi X / Y:"), inspectorCard), 1, 2);
    auto *xyRow = new QHBoxLayout();
    xyRow->setSpacing(6);
    xyRow->addWidget(m_kmNodeXSpin);
    xyRow->addWidget(m_kmNodeYSpin);
    nodeFormGrid->addLayout(xyRow, 1, 3);
    inspLayout->addLayout(nodeFormGrid);

    // Dynamic Swipe/Drag End Position Row (only visible when Swipe/Drag is chosen)
    m_kmDragEndWidget = new QWidget(inspectorCard);
    auto *dragEndRow = new QHBoxLayout(m_kmDragEndWidget);
    dragEndRow->setContentsMargins(0, 0, 0, 0);
    dragEndRow->setSpacing(8);
    m_kmNodeEndXSpin = makeSpin(m_kmDragEndWidget, 0.01, 0.99, 0.005, 3);
    m_kmNodeEndXSpin->setValue(0.500);
    m_kmNodeEndYSpin = makeSpin(m_kmDragEndWidget, 0.01, 0.99, 0.005, 3);
    m_kmNodeEndYSpin->setValue(0.360);
    auto *dragHint = new QLabel(QStringLiteral("Tip: Klik kanan / Shift+Klik pada layar radar 16:9 untuk atur tujuan Swipe."), m_kmDragEndWidget);
    dragHint->setProperty("role", "hint");
    dragEndRow->addWidget(new QLabel(QStringLiteral("Tujuan Swipe End X / Y:"), m_kmDragEndWidget));
    dragEndRow->addWidget(m_kmNodeEndXSpin);
    dragEndRow->addWidget(m_kmNodeEndYSpin);
    dragEndRow->addWidget(dragHint, 1);
    m_kmDragEndWidget->setVisible(false);
    inspLayout->addWidget(m_kmDragEndWidget);

    auto *nodeBtnRow = new QHBoxLayout();
    nodeBtnRow->setSpacing(8);
    auto *addNodeBtn = new QPushButton(QStringLiteral("+ Tambah Baru"), inspectorCard);
    addNodeBtn->setProperty("btnRole", "success");
    connect(addNodeBtn, &QPushButton::clicked, this, [this]() { addOrUpdateKeymapNode(false); });

    auto *updNodeBtn = new QPushButton(QStringLiteral("✓ Update Terpilih"), inspectorCard);
    updNodeBtn->setProperty("btnRole", "primary");
    connect(updNodeBtn, &QPushButton::clicked, this, [this]() { addOrUpdateKeymapNode(true); });

    auto *dupNodeBtn = new QPushButton(QStringLiteral("⧉ Duplikat"), inspectorCard);
    connect(dupNodeBtn, &QPushButton::clicked, this, &Dialog::duplicateSelectedKeymapNode);

    auto *resetNodeBtn = new QPushButton(QStringLiteral("↺ Reset"), inspectorCard);
    connect(resetNodeBtn, &QPushButton::clicked, this, &Dialog::resetKeymapNodeEditor);

    auto *delNodeBtn = new QPushButton(QStringLiteral("🗑 Hapus"), inspectorCard);
    delNodeBtn->setProperty("btnRole", "danger");
    connect(delNodeBtn, &QPushButton::clicked, this, &Dialog::deleteSelectedKeymapNode);

    nodeBtnRow->addWidget(addNodeBtn);
    nodeBtnRow->addWidget(updNodeBtn);
    nodeBtnRow->addWidget(dupNodeBtn);
    nodeBtnRow->addWidget(resetNodeBtn);
    nodeBtnRow->addStretch();
    nodeBtnRow->addWidget(delNodeBtn);
    inspLayout->addLayout(nodeBtnRow);
    nodeMgrLayout->addWidget(inspectorCard);
    root->addWidget(nodeMgrBox);

    // Wire Table <-> Inspector <-> 16:9 Screen Radar bidirectional sync
    connect(m_keymapNodesTable, &QTableWidget::itemSelectionChanged, this, [this]() {
        const int r = m_keymapNodesTable->currentRow();
        if (r < 0) return;
        QTableWidgetItem *it0 = m_keymapNodesTable->item(r, 0);
        QTableWidgetItem *it1 = m_keymapNodesTable->item(r, 1);
        QTableWidgetItem *it2 = m_keymapNodesTable->item(r, 2);
        if (!it0) return;
        const int jsonIdx = it0->data(Qt::UserRole).toInt();
        if (m_kmNodeCommentEdit) m_kmNodeCommentEdit->setText(it0->text());
        if (it1 && m_kmNodeKeyBtn) m_kmNodeKeyBtn->setValue(it1->data(Qt::UserRole).toString());
        if (it2 && m_kmNodeTypeBox) {
            const int idx = m_kmNodeTypeBox->findData(it2->data(Qt::UserRole).toString());
            if (idx >= 0) m_kmNodeTypeBox->setCurrentIndex(idx);
        }
        if (m_kmNodeXSpin && m_kmNodeYSpin) {
            const QPointF p = it0->data(Qt::UserRole + 1).toPointF();
            m_kmNodeXSpin->blockSignals(true);
            m_kmNodeYSpin->blockSignals(true);
            m_kmNodeXSpin->setValue(p.x());
            m_kmNodeYSpin->setValue(p.y());
            m_kmNodeXSpin->blockSignals(false);
            m_kmNodeYSpin->blockSignals(false);
        }
        if (m_kmNodeEndXSpin && m_kmNodeEndYSpin) {
            const QPointF ep = it0->data(Qt::UserRole + 2).toPointF();
            m_kmNodeEndXSpin->blockSignals(true);
            m_kmNodeEndYSpin->blockSignals(true);
            m_kmNodeEndXSpin->setValue(ep.x());
            m_kmNodeEndYSpin->setValue(ep.y());
            m_kmNodeEndXSpin->blockSignals(false);
            m_kmNodeEndYSpin->blockSignals(false);
        }
        if (m_keymapRadar) {
            m_keymapRadar->setSelectedJsonIndex(jsonIdx);
        }
        syncRadarFromEditor();
    });

    connect(m_kmNodeTypeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
        const bool isDrag = (m_kmNodeTypeBox->currentData().toString() == QStringLiteral("DRAG"));
        if (m_kmDragEndWidget) m_kmDragEndWidget->setVisible(isDrag);
        syncRadarFromEditor();
    });
    for (QDoubleSpinBox *sp : {m_kmNodeXSpin, m_kmNodeYSpin, m_kmNodeEndXSpin, m_kmNodeEndYSpin}) {
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &Dialog::syncRadarFromEditor);
    }
    connect(m_keymapRadar, &KeymapRadarWidget::nodeSelected, this, [this](int jsonIdx) {
        if (!m_keymapNodesTable) return;
        for (int r = 0; r < m_keymapNodesTable->rowCount(); ++r) {
            if (auto *it = m_keymapNodesTable->item(r, 0)) {
                if (it->data(Qt::UserRole).toInt() == jsonIdx) {
                    m_keymapNodesTable->selectRow(r);
                    m_keymapNodesTable->scrollToItem(it);
                    return;
                }
            }
        }
        // Node was filtered out — clear filter & select it
        if (m_kmSearchEdit) m_kmSearchEdit->clear();
        if (m_kmFilterTypeBox) m_kmFilterTypeBox->setCurrentIndex(0);
        for (int r = 0; r < m_keymapNodesTable->rowCount(); ++r) {
            if (auto *it = m_keymapNodesTable->item(r, 0)) {
                if (it->data(Qt::UserRole).toInt() == jsonIdx) {
                    m_keymapNodesTable->selectRow(r);
                    m_keymapNodesTable->scrollToItem(it);
                    break;
                }
            }
        }
    });
    connect(m_keymapRadar, &KeymapRadarWidget::positionEdited, this, [this](double nx, double ny) {
        if (m_kmNodeXSpin && m_kmNodeYSpin) {
            m_kmNodeXSpin->blockSignals(true);
            m_kmNodeYSpin->blockSignals(true);
            m_kmNodeXSpin->setValue(nx);
            m_kmNodeYSpin->setValue(ny);
            m_kmNodeXSpin->blockSignals(false);
            m_kmNodeYSpin->blockSignals(false);
        }
    });
    connect(m_keymapRadar, &KeymapRadarWidget::endPositionEdited, this, [this](double ex, double ey) {
        if (m_kmNodeEndXSpin && m_kmNodeEndYSpin) {
            m_kmNodeEndXSpin->blockSignals(true);
            m_kmNodeEndYSpin->blockSignals(true);
            m_kmNodeEndXSpin->setValue(ex);
            m_kmNodeEndYSpin->setValue(ey);
            m_kmNodeEndXSpin->blockSignals(false);
            m_kmNodeEndYSpin->blockSignals(false);
        }
    });

    // === CARD 3: 360 CAMERA SENSITIVITY, WASD & MACOS MOUSE CALIBRATION ===
    auto *sensBox = new QGroupBox(QStringLiteral("Sensitivitas Kamera 360°, Joystick WASD & Kalibrasi Mouse"), content);
    auto *sensLayout = new QVBoxLayout(sensBox);
    sensLayout->setContentsMargins(14, 16, 14, 14);
    sensLayout->setSpacing(10);

    auto *hintLbl = new QLabel(QStringLiteral("Angka speedRatio lebih KECIL = putaran kamera lebih CEPAT; lebih BESAR = lebih halus & presisi."), sensBox);
    hintLbl->setProperty("role", "hint");
    hintLbl->setWordWrap(true);
    sensLayout->addWidget(hintLbl);

    auto *grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(10);

    m_sensXSpin = makeSpin(sensBox, 0.25, 30.0, 0.25, 2);
    m_sensYSpin = makeSpin(sensBox, 0.25, 30.0, 0.25, 2);
    m_anchorXSpin = makeSpin(sensBox, 0.35, 0.90, 0.01, 3);
    m_anchorYSpin = makeSpin(sensBox, 0.15, 0.85, 0.01, 3);
    m_wasdLeftSpin = makeSpin(sensBox, 0.03, 0.30, 0.01, 3);
    m_wasdRightSpin = makeSpin(sensBox, 0.03, 0.30, 0.01, 3);
    m_wasdUpSpin = makeSpin(sensBox, 0.03, 0.35, 0.01, 3);
    m_wasdDownSpin = makeSpin(sensBox, 0.03, 0.35, 0.01, 3);

    grid->addWidget(new QLabel(QStringLiteral("Speed Ratio X (Kiri/Kanan):"), sensBox), 0, 0);
    grid->addWidget(m_sensXSpin, 0, 1);
    grid->addWidget(new QLabel(QStringLiteral("Speed Ratio Y (Atas/Bawah):"), sensBox), 0, 2);
    grid->addWidget(m_sensYSpin, 0, 3);

    grid->addWidget(new QLabel(QStringLiteral("Anchor Kamera X (startPos):"), sensBox), 1, 0);
    grid->addWidget(m_anchorXSpin, 1, 1);
    grid->addWidget(new QLabel(QStringLiteral("Anchor Kamera Y (startPos):"), sensBox), 1, 2);
    grid->addWidget(m_anchorYSpin, 1, 3);

    grid->addWidget(new QLabel(QStringLiteral("WASD Offset Kiri / Kanan:"), sensBox), 2, 0);
    auto *lrRow = new QHBoxLayout();
    lrRow->setSpacing(6);
    lrRow->addWidget(m_wasdLeftSpin);
    lrRow->addWidget(m_wasdRightSpin);
    grid->addLayout(lrRow, 2, 1);

    grid->addWidget(new QLabel(QStringLiteral("WASD Offset Atas / Bawah:"), sensBox), 2, 2);
    auto *udRow = new QHBoxLayout();
    udRow->setSpacing(6);
    udRow->addWidget(m_wasdUpSpin);
    udRow->addWidget(m_wasdDownSpin);
    grid->addLayout(udRow, 2, 3);
    sensLayout->addLayout(grid);

    // Live-update camera anchor reticle on the 16:9 Radar when tuning anchor spins
    auto updateCamAnchorOnRadar = [this]() {
        if (m_keymapRadar && m_anchorXSpin && m_anchorYSpin) {
            m_keymapRadar->setCameraAnchor(QPointF(m_anchorXSpin->value(), m_anchorYSpin->value()));
        }
    };
    connect(m_anchorXSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, updateCamAnchorOnRadar);
    connect(m_anchorYSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, updateCamAnchorOnRadar);

    auto *sensBtnRow = new QHBoxLayout();
    sensBtnRow->setSpacing(8);
    auto *saveApplyBtn = new QPushButton(QStringLiteral("Simpan Sensitivitas & Apply"), sensBox);
    saveApplyBtn->setProperty("btnRole", "success");
    connect(saveApplyBtn, &QPushButton::clicked, this, &Dialog::saveKeymapTuningToJson);

    auto *reloadJsonBtn = new QPushButton(QStringLiteral("Muat Ulang JSON"), sensBox);
    connect(reloadJsonBtn, &QPushButton::clicked, this, &Dialog::loadKeymapTuningFromJson);

    m_mouseLinearBtn = new QPushButton(QStringLiteral("Akselerasi Mouse macOS: Cek..."), sensBox);
    connect(m_mouseLinearBtn, &QPushButton::clicked, this, &Dialog::toggleMacMouseLinear);

    auto *restoreTpBtn = new QPushButton(QStringLiteral("Pulihkan Trackpad macOS"), sensBox);
    restoreTpBtn->setProperty("btnRole", "danger");
    connect(restoreTpBtn, &QPushButton::clicked, this, &Dialog::restoreMacTrackpadNow);

    sensBtnRow->addWidget(saveApplyBtn);
    sensBtnRow->addWidget(reloadJsonBtn);
    sensBtnRow->addWidget(m_mouseLinearBtn);
    sensBtnRow->addStretch();
    sensBtnRow->addWidget(restoreTpBtn);
    sensLayout->addLayout(sensBtnRow);
    root->addWidget(sensBox);

    root->addStretch();
    scroll->setWidget(content);
    outerLayout->addWidget(scroll);

    refreshMacMouseLinearButton();
    QTimer::singleShot(150, this, &Dialog::loadKeymapTuningFromJson);
}

void Dialog::initMobileTab(QWidget *parent)
{
    auto *outerLayout = new QVBoxLayout(parent);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea(parent);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget(scroll);
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(6, 6, 8, 12);
    root->setSpacing(12);

    // === CARD 1: CONNECTION DOCTOR ===
    auto *docBox = new QGroupBox(QStringLiteral("Status Koneksi Perangkat (Connection Doctor)"), content);
    auto *docLay = new QHBoxLayout(docBox);
    docLay->setContentsMargins(14, 16, 14, 12);
    docLay->setSpacing(8);
    m_doctorAdbBadge = new QLabel(QStringLiteral("ADB: Menunggu"), docBox);
    m_doctorAdbBadge->setProperty("role", "badge");
    m_doctorCompanionBadge = new QLabel(QStringLiteral("Companion APK: Cek..."), docBox);
    m_doctorCompanionBadge->setProperty("role", "badge");
    m_doctorTunnelBadge = new QLabel(QStringLiteral("USB Sync :27199: Standby"), docBox);
    m_doctorTunnelBadge->setProperty("role", "badge");
    auto *recheckBtn = new QPushButton(QStringLiteral("↻ Cek Status"), docBox);
    recheckBtn->setProperty("btnRole", "chip");
    connect(recheckBtn, &QPushButton::clicked, this, [this]() {
        const QString serial = ui->serialBox ? ui->serialBox->currentText().trimmed() : QString();
        if (!serial.isEmpty() && m_companionInstaller) {
            m_companionInstaller->checkDeviceCompanion(serial, false);
        }
        updateConnectionDoctorBadges();
    });
    docLay->addWidget(m_doctorAdbBadge);
    docLay->addWidget(m_doctorCompanionBadge);
    docLay->addWidget(m_doctorTunnelBadge);
    docLay->addStretch();
    docLay->addWidget(recheckBtn);
    root->addWidget(docBox);

    // === CARD 2: COMPANION APK MANAGER (AUTO-INSTALL DISABLED BY DEFAULT) ===
    auto *compBox = new QGroupBox(QStringLiteral("QtScrcpy Plus Companion APK (Android Overlay HUD)"), content);
    auto *compVBox = new QVBoxLayout(compBox);
    compVBox->setContentsMargins(14, 16, 14, 14);
    compVBox->setSpacing(10);

    // One-time migration for v1.2.0: ensure Auto-Download & Auto-Install defaults to OFF (false)
    QSettings plusSettings(QStringLiteral("xDiego1st"), QStringLiteral("QtScrcpyPlusUI"));
    if (!plusSettings.value(QStringLiteral("migratedAutoInstallOffV120"), false).toBool()) {
        plusSettings.setValue(QStringLiteral("autoInstallCompanion"), false);
        plusSettings.setValue(QStringLiteral("migratedAutoInstallOffV120"), true);
        UserBootConfig bootCfg = Config::getInstance().getUserBootConfig();
        bootCfg.autoInstallCompanion = false;
        Config::getInstance().setUserBootConfig(bootCfg);
    }

    m_autoInstallCompanionCheck = new QCheckBox(
        QStringLiteral("Auto-Download & Auto-Install Companion APK (+ Auto-Grant Izin Overlay) saat ADB terhubung"),
        compBox);
    m_autoInstallCompanionCheck->setChecked(Config::getInstance().getUserBootConfig().autoInstallCompanion);
    connect(m_autoInstallCompanionCheck, &QCheckBox::toggled, this, [](bool checked) {
        QSettings s(QStringLiteral("xDiego1st"), QStringLiteral("QtScrcpyPlusUI"));
        s.setValue(QStringLiteral("autoInstallCompanion"), checked);
        UserBootConfig bootCfg = Config::getInstance().getUserBootConfig();
        bootCfg.autoInstallCompanion = checked;
        Config::getInstance().setUserBootConfig(bootCfg);
    });
    compVBox->addWidget(m_autoInstallCompanionCheck);

    auto *optInHint = new QLabel(QStringLiteral(
        "Default OFF: Aplikasi tidak akan mengunduh atau memasang APK secara otomatis. "
        "Jika Companion APK sudah terpasang di HP, layanan HUD & USB Sync (:27199) tetap tersambung otomatis saat Start Mirror."),
        compBox);
    optInHint->setProperty("role", "hint");
    optInHint->setWordWrap(true);
    compVBox->addWidget(optInHint);

    auto *progRow = new QHBoxLayout();
    m_companionProgressBar = new QProgressBar(compBox);
    m_companionProgressBar->setRange(0, 100);
    m_companionProgressBar->setValue(0);
    m_companionProgressBar->setVisible(false);
    m_companionStageLabel = new QLabel(QStringLiteral("Siap — gunakan tombol di bawah untuk menginstal atau memperbarui APK secara manual."), compBox);
    m_companionStageLabel->setProperty("role", "hint");
    progRow->addWidget(m_companionProgressBar, 1);
    progRow->addWidget(m_companionStageLabel, 2);
    compVBox->addLayout(progRow);

    auto *compBtnRow = new QHBoxLayout();
    compBtnRow->setSpacing(10);
    m_installCompanionBtn = new QPushButton(QStringLiteral("⬇ Download & Install Companion APK"), compBox);
    m_installCompanionBtn->setProperty("btnRole", "primary");
    connect(m_installCompanionBtn, &QPushButton::clicked, this, [this]() {
        const QString serial = ui->serialBox->currentText().trimmed();
        if (m_companionInstaller) {
            m_companionInstaller->installOrUpdateCompanion(serial, true);
        }
    });

    auto *openOverlayBtn = new QPushButton(QStringLiteral("Buka Companion di HP"), compBox);
    connect(openOverlayBtn, &QPushButton::clicked, this, &Dialog::openPhoneOverlayApp);

    m_removeLegacyOverlayBtn = new QPushButton(QStringLiteral("Hapus Overlay Lama (v2.1)"), compBox);
    m_removeLegacyOverlayBtn->setProperty("btnRole", "danger");
    m_removeLegacyOverlayBtn->setVisible(false);
    connect(m_removeLegacyOverlayBtn, &QPushButton::clicked, this, [this]() {
        const QString serial = ui->serialBox->currentText().trimmed();
        if (m_companionInstaller) {
            m_companionInstaller->uninstallLegacyOverlay(serial);
        }
    });

    compBtnRow->addWidget(m_installCompanionBtn);
    compBtnRow->addWidget(openOverlayBtn);
    compBtnRow->addWidget(m_removeLegacyOverlayBtn);
    compBtnRow->addStretch();
    compVBox->addLayout(compBtnRow);
    root->addWidget(compBox);

    // === CARD 3: LIVE PHONE HUD CONTROLS & UTILITIES ===
    auto *hudBox = new QGroupBox(QStringLiteral("Kontrol Live HUD & Utilitas Layar HP"), content);
    auto *hudGrid = new QGridLayout(hudBox);
    hudGrid->setContentsMargins(14, 16, 14, 14);
    hudGrid->setHorizontalSpacing(10);
    hudGrid->setVerticalSpacing(10);

    auto *editOverlayBtn = new QPushButton(QStringLiteral("✎ Live Edit Layout di Layar HP"), hudBox);
    editOverlayBtn->setProperty("btnRole", "success");
    connect(editOverlayBtn, &QPushButton::clicked, this, &Dialog::triggerPhoneOverlayEdit);

    auto *remoteCaptureBtn = new QPushButton(QStringLiteral("🎯 Tangkap Tombol Mac → Kirim ke HP"), hudBox);
    connect(remoteCaptureBtn, &QPushButton::clicked, this, &Dialog::startRemoteKeyCaptureForPhone);

    m_showTouchesBtn = new QPushButton(QStringLiteral("Show Taps di HP: OFF"), hudBox);
    connect(m_showTouchesBtn, &QPushButton::clicked, this, &Dialog::togglePhoneShowTouches);

    hudGrid->addWidget(editOverlayBtn, 0, 0);
    hudGrid->addWidget(remoteCaptureBtn, 0, 1);
    hudGrid->addWidget(m_showTouchesBtn, 1, 0, 1, 2);
    root->addWidget(hudBox);

    // === CARD 4: QUICK SHORTCUT GUIDE ===
    auto *guideBox = new QGroupBox(QStringLiteral("Panduan Singkat Fitur Native"), content);
    auto *guideLayout = new QVBoxLayout(guideBox);
    auto *guideText = new QLabel(QStringLiteral(
        "<b>• Tombol <code>~</code> (Tilde):</b> Masuk / keluar mode kamera 360° &amp; kontrol WASD di layar HP.<br/>"
        "<b>• Hotkey Mouse Macro:</b> <code>F1</code> Arm/Disarm • <code>F7/F8</code> Ganti Preset • <code>F9</code> Cycle Scope (1x–6x) • <code>-/=</code> Fine-tune Pull.<br/>"
        "<b>• Mode Auto Hybrid:</b> Otomatis memakai <i>Direct Touch 0-Latency</i> di dalam mode <code>~</code> HP dan <i>macOS Quartz Cursor Fusion</i> di luar mode <code>~</code>.<br/>"
        "<b>• Native USB Sync (:27199):</b> Geser tombol langsung di HP atau di <i>16:9 Screen Radar</i> → otomatis tersimpan &amp; langsung diterapkan."),
        guideBox);
    guideText->setWordWrap(true);
    guideText->setProperty("role", "hint");
    guideLayout->addWidget(guideText);
    root->addWidget(guideBox);

    root->addStretch();
    scroll->setWidget(content);
    outerLayout->addWidget(scroll);
}

void Dialog::initAdvancedTab(QWidget *parent)
{
    auto *outer = new QVBoxLayout(parent);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(10);

    auto *cfgHost = new QWidget(parent);
    initAdvancedConfigUi(cfgHost);
    outer->addWidget(cfgHost, 1);

    if (ui->adbGroupBox) {
        ui->adbGroupBox->setParent(parent);
        outer->addWidget(ui->adbGroupBox, 0);
    }
}

void Dialog::setupRichTooltips()
{
    auto tip = [](QWidget *w, const QString &html) {
        if (w) w->setToolTip(html);
    };

    // Connection & Device List
    tip(ui->usbConnectBtn, QStringLiteral(
        "<b>Sambung Otomatis via USB (Disarankan)</b><br/>"
        "Mencari perangkat Android yang tercolok kabel USB lalu langsung membuka stream low-latency."));
    tip(ui->wifiConnectBtn, QStringLiteral(
        "<b>Sambung via Wi-Fi</b><br/>"
        "Menghubungkan ke HP lewat jaringan nirkabel (latensi lebih tinggi daripada kabel USB)."));
    tip(ui->startServerBtn, QStringLiteral(
        "<b>Mulai Server &amp; Mirroring</b><br/>"
        "Menjalankan scrcpy-server di perangkat terpilih dan otomatis memuat keymap di dropdown."));
    tip(ui->stopServerBtn, QStringLiteral(
        "<b>Hentikan Server Perangkat Terpilih</b><br/>"
        "Menutup jendela mirror untuk serial perangkat yang sedang dipilih."));
    tip(ui->stopAllServerBtn, QStringLiteral(
        "<b>Hentikan Semua Koneksi Mirror</b><br/>"
        "Menutup seluruh sesi QtScrcpy yang aktif secara bersih."));
    tip(ui->updateDevice, QStringLiteral(
        "<b>Refresh Daftar Perangkat ADB</b><br/>"
        "Memindai ulang HP Android yang terhubung via USB maupun Wi-Fi."));
    tip(ui->autoUpdatecheckBox, QStringLiteral(
        "<b>Auto Refresh Perangkat (5 detik)</b><br/>"
        "Matikan saat bermain game agar tidak ada polling ADB berkala di background."));
    tip(ui->useSingleModeCheck, QStringLiteral(
        "<b>Simple Mode</b><br/>"
        "Menyembunyikan panel pengaturan lengkap agar tampilan lebih ringkas."));

    // Stream & Performance Config
    tip(ui->bitRateEdit, QStringLiteral(
        "<b>Bitrate Video Stream</b><br/>"
        "• Mode lihat layar HP saja: <b>100–250 Kbps</b> (super buram, paling ringan di USB).<br/>"
        "• Mode lihat di layar Mac: <b>2–6 Mbps</b> (gambar tajam)."));
    tip(ui->bitRateBox, QStringLiteral(
        "<b>Satuan Bitrate (Kbps / Mbps)</b><br/>"
        "Gunakan <b>Kbps</b> untuk mode ultra-ringan (100 Kbps) atau <b>Mbps</b> untuk HD."));
    tip(ui->maxSizeBox, QStringLiteral(
        "<b>Resolusi Video Maksimal</b><br/>"
        "<b>640</b> paling enteng untuk CPU/GPU saat kamu hanya melihat layar HP asli.<br/>"
        "<b>1080 / original</b> lebih tajam untuk dilihat di layar Mac."));
    tip(ui->decodeModeBox, QStringLiteral(
        "<b>Mesin Dekoder Video macOS</b><br/>"
        "Pilih <b>VideoToolbox + Metal (Apple Silicon Only)</b> untuk dekode hardware GPU (CPU nyaris 0%, latensi terendah)."));
    tip(ui->codecModeBox, QStringLiteral(
        "<b>Preset Encoder Android</b><br/>"
        "Biarkan <b>Default (Auto)</b> agar mengikuti bitrate &amp; ukuran manualmu."));
    tip(ui->lockOrientationBox, QStringLiteral(
        "<b>Kunci Orientasi Layar</b><br/>"
        "Biarkan <b>no lock</b> agar otomatis mengikuti rotasi Portrait ↔ Landscape HP."));

    // Keymap controls
    tip(ui->gameBox, QStringLiteral(
        "<b>Profil Keymap Aktif (.json)</b><br/>"
        "Menentukan pemetaan tombol keyboard/mouse ke koordinat sentuhan HP."));
    tip(ui->refreshGameScriptBtn, QStringLiteral(
        "<b>Refresh Daftar Keymap</b><br/>"
        "Memuat ulang daftar file .json dari folder keymap."));
    tip(ui->applyScriptBtn, QStringLiteral(
        "<b>Terapkan Keymap Sekarang</b><br/>"
        "Membaca ulang file JSON aktif dari disk dan langsung menerapkannya tanpa restart stream."));

    // Checkboxes
    tip(ui->fpsCheck, QStringLiteral(
        "<b>Tampilkan Penghitung FPS</b><br/>"
        "Disarankan <b>OFF</b> saat gaming agar tidak menambah beban gambar overlay di Qt."));
    tip(ui->alwaysTopCheck, QStringLiteral(
        "<b>Jendela Selalu di Atas (Always on Top)</b><br/>"
        "Membuat jendela mirror mengambang di atas aplikasi lain."));
    tip(ui->closeScreenCheck, QStringLiteral(
        "<b>Matikan Layar HP Otomatis</b><br/>"
        "<b>OFF</b> jika kamu bermain sambil melihat layar HP asli!"));
    tip(ui->notDisplayCheck, QStringLiteral(
        "<b>Rekam di Background (Tanpa Menampilkan Video)</b><br/>"
        "Merekam layar HP langsung ke file tanpa membuka jendela tampilan mirror."));
    tip(ui->showToolbar, QStringLiteral(
        "<b>Tampilkan Toolbar Samping Mirror</b><br/>"
        "Menampilkan bilah kontrol cepat (Home, Back, Screenshot, Mouse Macro) di samping jendela mirror."));
    tip(ui->useReverseCheck, QStringLiteral(
        "<b>Reverse Connection</b><br/>"
        "Gunakan adb reverse jika tunnel forward bermasalah (default OFF sudah optimal di USB)."));
    tip(ui->recordScreenCheck, QStringLiteral(
        "<b>Rekam Layar</b><br/>"
        "Disarankan <b>OFF</b> saat gaming agar tidak menambah beban I/O disk."));

    // ADB controls
    tip(ui->adbCommandEdt, QStringLiteral(
        "<b>Perintah ADB Kustom</b><br/>"
        "Jalankan perintah ADB langsung ke perangkat (contoh: <code>shell wm size</code>)."));
    tip(ui->adbCommandBtn, QStringLiteral(
        "<b>Eksekusi Perintah ADB</b><br/>"
        "Menjalankan teks perintah di kotak sebelah kiri."));
    tip(ui->stopAdbBtn, QStringLiteral(
        "<b>Hentikan Proses ADB</b><br/>"
        "Mematikan perintah ADB yang sedang berjalan."));
    tip(ui->clearOut, QStringLiteral(
        "<b>Bersihkan Log</b><br/>"
        "Menghapus seluruh isi kotak konsol log di bawah."));

    // Advanced Config tooltips
    tip(m_configMaxFpsSpin, QStringLiteral(
        "<b>Batas FPS Maksimal Stream (Android 10+)</b><br/>"
        "Setel <b>60</b> agar gerakan stream halus tanpa patah-patah (0 = tanpa batas)."));
    tip(m_configRenderExpiredCheck, QStringLiteral(
        "<b>Render Frame Kedaluwarsa</b><br/>"
        "<b>WAJIB OFF</b> untuk latensi terendah — frame lama langsung dilewati tanpa antre."));
    tip(m_configAdbPathEdit, QStringLiteral(
        "<b>Path Binary ADB Kustom</b><br/>"
        "Arahkan ke Android SDK Platform-Tools ADB terbaru (arm64 native) agar koneksi USB paling stabil."));

    // Emulator Pro Tab tooltips
    tip(m_sensXSpin, QStringLiteral(
        "<b>Sensitivitas Horizontal (speedRatioX)</b><br/>"
        "Angka lebih <b>kecil</b> = putaran kiri/kanan lebih <b>cepat</b>.<br/>"
        "Angka lebih <b>besar</b> = putaran lebih <b>halus &amp; presisi</b>."));
    tip(m_sensYSpin, QStringLiteral(
        "<b>Sensitivitas Vertikal (speedRatioY)</b><br/>"
        "Mengatur kecepatan gerak kamera atas/bawah di mode <code>~</code>."));
    tip(m_anchorXSpin, QStringLiteral(
        "<b>Titik Awal Jari Kamera X (0.35–0.90)</b><br/>"
        "Posisi horizontal jari virtual di sisi kanan layar HP. Disarankan <b>0.60–0.68</b>."));
    tip(m_anchorYSpin, QStringLiteral(
        "<b>Titik Awal Jari Kamera Y (0.15–0.85)</b><br/>"
        "Posisi vertikal jari virtual kamera di area kosong layar HP."));
    tip(m_wasdLeftSpin, QStringLiteral("<b>Jarak Geser Kiri (A)</b> dalam rasio lebar layar (contoh: 0.10)."));
    tip(m_wasdRightSpin, QStringLiteral("<b>Jarak Geser Kanan (D)</b> dalam rasio lebar layar (contoh: 0.10)."));
    tip(m_wasdUpSpin, QStringLiteral("<b>Jarak Geser Atas (W)</b> dalam rasio tinggi layar (0.18–0.22 memudahkan lari/sprint)."));
    tip(m_wasdDownSpin, QStringLiteral("<b>Jarak Geser Bawah (S)</b> dalam rasio tinggi layar (contoh: 0.18)."));
    tip(m_mouseLinearBtn, QStringLiteral(
        "<b>Akselerasi Mouse macOS (Pointer Acceleration)</b><br/>"
        "Matikan akselerasi (<b>Linear 1:1</b>) agar kecepatan geser mouse selalu konsisten seperti di Windows/emulator."));
    tip(m_showTouchesBtn, QStringLiteral(
        "<b>Indikator Titik Sentuh Android (Show Taps)</b><br/>"
        "Menampilkan titik putih di layar HP setiap kali sentuhan dikirim — berguna untuk mengecek akurasi posisi tombol."));
}

void Dialog::applyUltraSmoothPhonePreset()
{
    ui->codecModeBox->setCurrentIndex(0);
    ui->maxSizeBox->setCurrentIndex(3); // 1280 fine touch-coordinate grid
    ui->bitRateEdit->setText(QStringLiteral("100"));
    ui->bitRateBox->setCurrentText(QStringLiteral("Kbps"));
    ui->fpsCheck->setChecked(false);
    ui->closeScreenCheck->setChecked(false);
    ui->recordScreenCheck->setChecked(false);
#if defined(Q_OS_MACOS) && defined(__arm64__)
    if (ui->decodeModeBox->count() > 1) {
        ui->decodeModeBox->setCurrentIndex(1); // VideoToolbox + Metal
    }
#endif
    if (m_configMaxFpsSpin) m_configMaxFpsSpin->setValue(30);
    if (m_configRenderExpiredCheck) m_configRenderExpiredCheck->setChecked(false);
    saveAdvancedConfig();
    updateBootConfig(false);
    outLog(QStringLiteral("[Preset] Mode Layar HP Realtime 0-Latency aktif: 1280 Touch-Grid, 100 Kbps Buram, 30 FPS, VideoToolbox+Metal, ShowFPS OFF."));
}

void Dialog::applyHdMirrorPreset()
{
    ui->codecModeBox->setCurrentIndex(0);
    ui->maxSizeBox->setCurrentIndex(2); // 1080
    ui->bitRateEdit->setText(QStringLiteral("4"));
    ui->bitRateBox->setCurrentText(QStringLiteral("Mbps"));
    ui->fpsCheck->setChecked(false);
#if defined(Q_OS_MACOS) && defined(__arm64__)
    if (ui->decodeModeBox->count() > 1) {
        ui->decodeModeBox->setCurrentIndex(1); // VideoToolbox + Metal
    }
#endif
    if (m_configMaxFpsSpin) m_configMaxFpsSpin->setValue(60);
    if (m_configRenderExpiredCheck) m_configRenderExpiredCheck->setChecked(false);
    saveAdvancedConfig();
    updateBootConfig(false);
    outLog(QStringLiteral("[Preset] Mode HD 1080p aktif: 1080p, 4 Mbps, 60 FPS, VideoToolbox+Metal."));
}

void Dialog::loadKeymapTuningFromJson()
{
    if (!m_sensXSpin || !ui->gameBox) return;
    const QString fileName = ui->gameBox->currentText().trimmed();
    if (fileName.isEmpty()) {
        if (m_keymapFileBadge) m_keymapFileBadge->setText(QStringLiteral("Keymap aktif: -"));
        return;
    }
    if (m_keymapFileBadge) m_keymapFileBadge->setText(QStringLiteral("Keymap: ") + fileName);

    QString fullPath = QDir(getKeyMapPath()).filePath(fileName);
    if (!QFileInfo::exists(fullPath)) {
        fullPath = QDir(getDefaultKeyMapPath()).filePath(fileName);
    }
    QFile f(fullPath);
    if (!f.open(QIODevice::ReadOnly)) return;

    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    const QJsonObject mm = root.value(QStringLiteral("mouseMoveMap")).toObject();
    const double baseRatio = mm.value(QStringLiteral("speedRatio")).toDouble(10.0);
    m_sensXSpin->setValue(mm.contains(QStringLiteral("speedRatioX")) ? mm.value(QStringLiteral("speedRatioX")).toDouble(baseRatio) : baseRatio);
    m_sensYSpin->setValue(mm.contains(QStringLiteral("speedRatioY")) ? mm.value(QStringLiteral("speedRatioY")).toDouble(baseRatio) : baseRatio);
    const QJsonObject sp = mm.value(QStringLiteral("startPos")).toObject();
    m_anchorXSpin->setValue(sp.value(QStringLiteral("x")).toDouble(0.65));
    m_anchorYSpin->setValue(sp.value(QStringLiteral("y")).toDouble(0.45));

    const QJsonArray nodes = root.value(QStringLiteral("keyMapNodes")).toArray();
    for (const QJsonValue &val : nodes) {
        const QJsonObject obj = val.toObject();
        if (obj.value(QStringLiteral("type")).toString() == QStringLiteral("KMT_STEER_WHEEL")) {
            m_wasdLeftSpin->setValue(obj.value(QStringLiteral("leftOffset")).toDouble(0.10));
            m_wasdRightSpin->setValue(obj.value(QStringLiteral("rightOffset")).toDouble(0.10));
            m_wasdUpSpin->setValue(obj.value(QStringLiteral("upOffset")).toDouble(0.20));
            m_wasdDownSpin->setValue(obj.value(QStringLiteral("downOffset")).toDouble(0.18));
            break;
        }
    }
    refreshKeymapNodesTable();
}

void Dialog::saveKeymapTuningToJson()
{
    const QString fileName = ui->gameBox->currentText().trimmed();
    if (fileName.isEmpty()) return;

    const QString userPath = QDir(getKeyMapPath()).filePath(fileName);
    QString readPath = QFileInfo::exists(userPath) ? userPath : QDir(getDefaultKeyMapPath()).filePath(fileName);
    QFile f(readPath);
    if (!f.open(QIODevice::ReadOnly)) {
        outLog(QStringLiteral("[Keymap] Gagal membaca ") + readPath);
        return;
    }
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return;

    QJsonObject root = doc.object();
    QJsonObject mm = root.value(QStringLiteral("mouseMoveMap")).toObject();
    mm.insert(QStringLiteral("speedRatioX"), m_sensXSpin->value());
    mm.insert(QStringLiteral("speedRatioY"), m_sensYSpin->value());
    QJsonObject sp = mm.value(QStringLiteral("startPos")).toObject();
    sp.insert(QStringLiteral("x"), m_anchorXSpin->value());
    sp.insert(QStringLiteral("y"), m_anchorYSpin->value());
    mm.insert(QStringLiteral("startPos"), sp);
    root.insert(QStringLiteral("mouseMoveMap"), mm);

    QJsonArray nodes = root.value(QStringLiteral("keyMapNodes")).toArray();
    for (int i = 0; i < nodes.size(); ++i) {
        QJsonObject obj = nodes.at(i).toObject();
        if (obj.value(QStringLiteral("type")).toString() == QStringLiteral("KMT_STEER_WHEEL")) {
            obj.insert(QStringLiteral("leftOffset"), m_wasdLeftSpin->value());
            obj.insert(QStringLiteral("rightOffset"), m_wasdRightSpin->value());
            obj.insert(QStringLiteral("upOffset"), m_wasdUpSpin->value());
            obj.insert(QStringLiteral("downOffset"), m_wasdDownSpin->value());
            nodes.replace(i, obj);
            break;
        }
    }
    root.insert(QStringLiteral("keyMapNodes"), nodes);

    QFile outF(userPath);
    if (!outF.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        outLog(QStringLiteral("[Keymap] Gagal menulis ") + userPath);
        return;
    }
    outF.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    outF.close();

    refreshKeymapNodesTable();
    on_applyScriptBtn_clicked();
    outLog(QStringLiteral("[Keymap] Sensitivitas & WASD disimpan ke %1 dan langsung diterapkan!").arg(fileName));
}

void Dialog::refreshMacMouseLinearButton()
{
    if (!m_mouseLinearBtn) return;
#ifdef Q_OS_MACOS
    QProcess p;
    p.start(QStringLiteral("defaults"), {QStringLiteral("read"), QStringLiteral("-g"), QStringLiteral("com.apple.mouse.linear")});
    p.waitForFinished(1500);
    const QString out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    const bool isLinear = (out == QStringLiteral("1") || out.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0);
    m_mouseLinearBtn->setText(isLinear
        ? QStringLiteral("Akselerasi Mouse macOS: MATI (Linear 1:1 ✓)")
        : QStringLiteral("Akselerasi Mouse macOS: AKTIF (Klik Matikan)"));
#else
    m_mouseLinearBtn->setVisible(false);
#endif
}

void Dialog::toggleMacMouseLinear()
{
#ifdef Q_OS_MACOS
    const bool currentlyLinear = m_mouseLinearBtn && m_mouseLinearBtn->text().contains(QStringLiteral("Linear 1:1"));
    const QString nextVal = currentlyLinear ? QStringLiteral("false") : QStringLiteral("true");
    QProcess::execute(QStringLiteral("defaults"),
                      {QStringLiteral("write"), QStringLiteral("-g"), QStringLiteral("com.apple.mouse.linear"), QStringLiteral("-bool"), nextVal});
    refreshMacMouseLinearButton();
    outLog(QStringLiteral("[macOS] Pointer acceleration linear=%1").arg(nextVal));
#endif
}

void Dialog::togglePhoneShowTouches()
{
    const QString serial = ui->serialBox->currentText().trimmed();
    if (serial.isEmpty()) {
        outLog(QStringLiteral("[ADB] Tidak ada perangkat terpilih."));
        return;
    }
    m_showTouchesOn = !m_showTouchesOn;
    QString adbBin = Config::getInstance().getAdbPath();
    if (adbBin.isEmpty()) adbBin = QStringLiteral("adb");
    QProcess::startDetached(adbBin, {QStringLiteral("-s"), serial, QStringLiteral("shell"),
                                     QStringLiteral("settings"), QStringLiteral("put"), QStringLiteral("system"),
                                     QStringLiteral("show_touches"), m_showTouchesOn ? QStringLiteral("1") : QStringLiteral("0")});
    if (m_showTouchesBtn) {
        m_showTouchesBtn->setText(m_showTouchesOn
            ? QStringLiteral("Show Taps di HP: ON (Klik Matikan)")
            : QStringLiteral("Show Taps di HP: OFF (Klik Nyalakan)"));
    }
    outLog(QStringLiteral("[HP] Show Taps diubah ke: %1").arg(m_showTouchesOn ? QStringLiteral("ON") : QStringLiteral("OFF")));
}

void Dialog::openPhoneOverlayApp()
{
    const QString serial = ui->serialBox->currentText().trimmed();
    if (serial.isEmpty()) {
        outLog(QStringLiteral("[Companion] Tidak ada perangkat terpilih."));
        return;
    }
    if (m_companionInstaller) {
        m_companionInstaller->openCompanionActivity(serial);
    }
    outLog(QStringLiteral("[Companion] Membuka QtScrcpy Plus Companion di HP..."));
}

void Dialog::triggerPhoneOverlayEdit()
{
    const QString serial = ui->serialBox->currentText().trimmed();
    if (serial.isEmpty()) {
        outLog(QStringLiteral("[Companion] Tidak ada perangkat terpilih."));
        return;
    }
    if (m_overlayBridge) {
        if (m_overlayBridge->activeSerial() != serial) {
            m_overlayBridge->startSession(serial);
        }
        m_overlayBridge->setRemoteEditMode(true);
        outLog(QStringLiteral("[Companion] Sinyal Live Edit Layout dikirim ke layar HP!"));
    }
}

QPointer<qsc::IDevice> Dialog::findActiveGameDevice() const
{
    if (ui && ui->serialBox) {
        const QString curSerial = ui->serialBox->currentText().trimmed();
        if (!curSerial.isEmpty()) {
            auto dev = qsc::IDeviceManage::getInstance().getDevice(curSerial);
            if (dev && dev->isCurrentCustomKeymap()) {
                return dev;
            }
        }
    }
    for (const QString &serial : m_connectedSerials) {
        auto dev = qsc::IDeviceManage::getInstance().getDevice(serial);
        if (dev && dev->isCurrentCustomKeymap()) {
            return dev;
        }
    }
    return nullptr;
}

void Dialog::setupRecoilAndCompanionIntegration()
{
    m_companionInstaller = new Companion::CompanionInstaller(this);
    m_overlayBridge = new Companion::OverlaySyncBridge(this);

    if (m_recoilStudio) {
        connect(m_recoilStudio, &Recoil::RecoilStudioWidget::statusLogRequested, this,
                [this](const QString &msg) { outLog(msg); });
        connect(m_recoilStudio, &Recoil::RecoilStudioWidget::popOutToggleRequested, this,
                &Dialog::toggleNrtuiPopOut);
    }

    // Wire Hybrid Mouse Macro Dispatcher:
    // 1. Direct 0-latency Touch-Delta into InputConvertGame whenever an Android device is in ~ FPS mode
    // 2. Native macOS Quartz CursorFusionState + CGEventTap + CGWarp outside ~ mode (or in macos_quartz mode)
    auto &recoilEng = Recoil::RecoilEngine::instance();
    connect(&recoilEng, &Recoil::RecoilEngine::openStudioRequested, this, &Dialog::openNrtuiStudio);
    recoilEng.setDeltaDispatcher([this](double dx, double dy, bool lmbDown, bool rmbDown) {
        const QString mode = Recoil::RecoilEngine::instance().backendMode();
        auto device = findActiveGameDevice();
        const bool inGameTouchMode = !device.isNull();
#ifdef Q_OS_MACOS
        Recoil::MacOSRecoilBackend::instance().setDirectTouchBypass(
            inGameTouchMode && mode != QStringLiteral("macos_quartz"));
#endif
        if (mode == QStringLiteral("auto") || mode == QStringLiteral("direct_touch")) {
            if (inGameTouchMode) {
                QSize frameSz(1280, 720);
                QSize showSz(880, 400);
                if (auto *vf = static_cast<VideoForm *>(device->getUserData())) {
                    if (vf->frameSize().isValid()) frameSz = vf->frameSize();
                    const QRect rc = vf->videoContentGlobalRect();
                    if (rc.isValid()) showSz = rc.size();
                }
                device->injectRecoilDelta(dx, dy, frameSz, showSz);
                return;
            }
            if (mode == QStringLiteral("direct_touch")) {
                return;
            }
        }
#ifdef Q_OS_MACOS
        if (mode == QStringLiteral("auto") || mode == QStringLiteral("macos_quartz")) {
            Recoil::MacOSRecoilBackend::instance().setFiringState(true);
            Recoil::MacOSRecoilBackend::instance().queueRecoil(
                dx, dy, lmbDown, rmbDown, inGameTouchMode);
        }
#endif
    });
    recoilEng.setGameModeQuery([this]() -> bool {
        return !findActiveGameDevice().isNull();
    });

    auto syncRecoilHudAndPhone = [this]() {
        const auto snap = Recoil::RecoilEngine::instance().snapshot();
        if (m_headerRecoilBtn) {
            m_headerRecoilBtn->setText(QStringLiteral("⚡ Mouse Macro: %1 (%2)")
                                           .arg(snap.state, snap.scopeName));
            m_headerRecoilBtn->setProperty("btnRole", snap.firing ? "danger" : (snap.armed ? "success" : "chip"));
            m_headerRecoilBtn->style()->unpolish(m_headerRecoilBtn);
            m_headerRecoilBtn->style()->polish(m_headerRecoilBtn);
        }
        if (m_menuArmAction) {
            m_menuArmAction->setText(snap.armed
                ? QStringLiteral("■ Disarm Mouse Macro (F1)")
                : QStringLiteral("⚡ Arm Mouse Macro (F1)"));
        }
        if (m_overlayBridge && m_overlayBridge->isConnected()) {
            m_overlayBridge->broadcastRecoilTelemetry(
                snap.state, snap.scopeName, qRound(snap.pullRateY), snap.presetName);
        }
    };
    connect(&recoilEng, &Recoil::RecoilEngine::hudStateChanged, this, syncRecoilHudAndPhone);
    syncRecoilHudAndPhone();

    // Wire CompanionInstaller signals
    connect(m_companionInstaller, &Companion::CompanionInstaller::statusLog, this,
            [this](const QString &msg) { outLog(msg); });
    connect(m_companionInstaller, &Companion::CompanionInstaller::progressChanged, this,
            [this](int pct, const QString &stage) {
                if (m_companionProgressBar) {
                    m_companionProgressBar->setVisible(pct > 0 && pct < 100);
                    m_companionProgressBar->setValue(pct);
                }
                if (m_companionStageLabel) {
                    m_companionStageLabel->setText(stage);
                }
            });
    connect(m_companionInstaller, &Companion::CompanionInstaller::companionStatusUpdated, this,
            [this](const QString &, bool installed, const QString &verName, int verCode, bool legacyDetected) {
                m_companionInstalled = installed;
                m_companionVerText = installed
                    ? QStringLiteral("v%1 (%2)").arg(verName.isEmpty() ? QStringLiteral("1.0.0") : verName).arg(verCode)
                    : QStringLiteral("Belum Terpasang");
                if (m_removeLegacyOverlayBtn) {
                    m_removeLegacyOverlayBtn->setVisible(legacyDetected);
                }
                updateConnectionDoctorBadges();
            });
    connect(m_companionInstaller, &Companion::CompanionInstaller::installFinished, this,
            [this](const QString &serial, bool success, const QString &msg) {
                if (success) {
                    outLog(QStringLiteral("[Companion] Sukses terpasang (%1)! Menghubungkan USB Sync Bridge...").arg(msg));
                    if (m_overlayBridge) {
                        m_overlayBridge->startSession(serial);
                    }
                } else {
                    outLog(QStringLiteral("[Companion] Gagal memasang APK: %1").arg(msg));
                }
            });

    // Wire Native USB OverlaySyncBridge
    m_overlayBridge->setCursorTargetProvider([](const QString &serial) {
        Companion::OverlaySyncBridge::CursorTargetInfo info;
        auto device = qsc::IDeviceManage::getInstance().getDevice(serial);
        if (!device) return info;
        if (auto *vf = static_cast<VideoForm *>(device->getUserData())) {
            info.valid = vf->isVisible();
            info.cursorGrabbed = vf->isCursorGrabbed();
            info.globalContentRect = vf->videoContentGlobalRect();
        }
        return info;
    });
    m_overlayBridge->setKeymapResolver(
        []() { return getKeyMapPath(); },
        []() { return getDefaultKeyMapPath(); },
        [this]() { return ui->gameBox ? ui->gameBox->currentText().trimmed() : QString(); },
        [this]() {
            QStringList all;
            if (ui->gameBox) {
                for (int i = 0; i < ui->gameBox->count(); ++i) {
                    all.append(ui->gameBox->itemText(i));
                }
            }
            return all;
        }
    );
    connect(m_overlayBridge, &Companion::OverlaySyncBridge::statusLog, this,
            [this](const QString &msg) { outLog(msg); });
    connect(m_overlayBridge, &Companion::OverlaySyncBridge::connectionStateChanged, this,
            [this, syncRecoilHudAndPhone](bool connected, const QString &) {
                updateConnectionDoctorBadges();
                if (connected) syncRecoilHudAndPhone();
            });
    connect(m_overlayBridge, &Companion::OverlaySyncBridge::keymapSavedFromPhone, this,
            [this](const QString &) {
                loadKeymapTuningFromJson();
                on_applyScriptBtn_clicked();
            });
    connect(m_overlayBridge, &Companion::OverlaySyncBridge::profileSwitchRequestedFromPhone, this,
            [this](const QString &profileName) {
                if (!ui->gameBox) return;
                const int idx = ui->gameBox->findText(profileName);
                if (idx >= 0) {
                    ui->gameBox->setCurrentIndex(idx);
                    on_applyScriptBtn_clicked();
                    outLog(QStringLiteral("[OverlayBridge] Profil keymap dialihkan dari HP -> %1").arg(profileName));
                }
            });
    connect(m_overlayBridge, &Companion::OverlaySyncBridge::remoteKeyCaptureRequested, this,
            &Dialog::startRemoteKeyCaptureForPhone);

    m_remoteCaptureTimeout.setSingleShot(true);
    connect(&m_remoteCaptureTimeout, &QTimer::timeout, this, [this]() {
        if (m_remoteCaptureActive) {
            stopRemoteKeyCaptureForPhone();
            outLog(QStringLiteral("[KeyCapture] Waktu tangkap tombol untuk HP habis (10 detik)."));
        }
    });

    updateConnectionDoctorBadges();
}

void Dialog::syncRadarFromEditor()
{
    if (!m_keymapRadar || !m_kmNodeXSpin || !m_kmNodeYSpin) return;
    const bool isDrag = (m_kmNodeTypeBox && m_kmNodeTypeBox->currentData().toString() == QStringLiteral("DRAG"));
    const double ex = m_kmNodeEndXSpin ? m_kmNodeEndXSpin->value() : m_kmNodeXSpin->value();
    const double ey = m_kmNodeEndYSpin ? m_kmNodeEndYSpin->value() : qBound(0.05, m_kmNodeYSpin->value() - 0.14, 0.95);
    m_keymapRadar->setDraftPosition(m_kmNodeXSpin->value(), m_kmNodeYSpin->value(), isDrag, ex, ey);
}

void Dialog::resetKeymapNodeEditor()
{
    if (m_keymapNodesTable) {
        m_keymapNodesTable->clearSelection();
        m_keymapNodesTable->setCurrentCell(-1, -1);
    }
    if (m_kmNodeCommentEdit) m_kmNodeCommentEdit->clear();
    if (m_kmNodeTypeBox) m_kmNodeTypeBox->setCurrentIndex(0);
    if (m_kmNodeKeyBtn) m_kmNodeKeyBtn->setValue(QStringLiteral("Key_F"));
    if (m_kmNodeXSpin) m_kmNodeXSpin->setValue(0.500);
    if (m_kmNodeYSpin) m_kmNodeYSpin->setValue(0.500);
    if (m_kmNodeEndXSpin) m_kmNodeEndXSpin->setValue(0.500);
    if (m_kmNodeEndYSpin) m_kmNodeEndYSpin->setValue(0.360);
    if (m_kmDragEndWidget) m_kmDragEndWidget->setVisible(false);
    if (m_keymapRadar) {
        m_keymapRadar->setSelectedJsonIndex(-1);
        syncRadarFromEditor();
    }
}

void Dialog::refreshKeymapNodesTable()
{
    if (!m_keymapNodesTable || !ui->gameBox) return;
    int prevSelectedJsonIdx = -1;
    if (m_keymapNodesTable->currentRow() >= 0) {
        if (auto *it = m_keymapNodesTable->item(m_keymapNodesTable->currentRow(), 0)) {
            prevSelectedJsonIdx = it->data(Qt::UserRole).toInt();
        }
    }

    m_keymapNodesTable->blockSignals(true);
    m_keymapNodesTable->setRowCount(0);
    const QString fileName = ui->gameBox->currentText().trimmed();
    if (fileName.isEmpty()) {
        m_keymapNodesTable->blockSignals(false);
        return;
    }

    QString fullPath = QDir(getKeyMapPath()).filePath(fileName);
    if (!QFileInfo::exists(fullPath)) {
        fullPath = QDir(getDefaultKeyMapPath()).filePath(fileName);
    }
    QFile f(fullPath);
    if (!f.open(QIODevice::ReadOnly)) {
        m_keymapNodesTable->blockSignals(false);
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        m_keymapNodesTable->blockSignals(false);
        return;
    }

    const QJsonObject rootObj = doc.object();
    const QJsonObject mmObj = rootObj.value(QStringLiteral("mouseMoveMap")).toObject();
    const QJsonObject camSp = mmObj.value(QStringLiteral("startPos")).toObject();
    if (m_keymapRadar) {
        m_keymapRadar->setCameraAnchor(QPointF(
            camSp.value(QStringLiteral("x")).toDouble(0.643),
            camSp.value(QStringLiteral("y")).toDouble(0.344)));
    }

    const QString searchQ = m_kmSearchEdit ? m_kmSearchEdit->text().trimmed().toLower() : QString();
    const QString typeFilter = m_kmFilterTypeBox ? m_kmFilterTypeBox->currentData().toString() : QStringLiteral("ALL");

    const QJsonArray nodes = rootObj.value(QStringLiteral("keyMapNodes")).toArray();
    QVector<KeymapRadarNode> radarNodes;
    bool hasSteer = false;
    QPointF steerCenter(0.164, 0.745);
    double steerRx = 0.10;
    double steerRy = 0.19;
    int totalButtons = 0;
    int shownButtons = 0;
    int restoreRow = -1;

    QFont boldFont = font();
    boldFont.setBold(true);
    QFont monoFont(QStringLiteral("Menlo"));
    monoFont.setStyleHint(QFont::Monospace);
    monoFont.setPointSizeF(11.0);

    for (int i = 0; i < nodes.size(); ++i) {
        const QJsonObject obj = nodes.at(i).toObject();
        const QString type = obj.value(QStringLiteral("type")).toString();
        if (type == QStringLiteral("KMT_STEER_WHEEL")) {
            const QJsonObject cp = obj.value(QStringLiteral("centerPos")).toObject();
            hasSteer = true;
            steerCenter = QPointF(cp.value(QStringLiteral("x")).toDouble(0.164),
                                  cp.value(QStringLiteral("y")).toDouble(0.745));
            steerRx = 0.5 * (obj.value(QStringLiteral("leftOffset")).toDouble(0.10)
                           + obj.value(QStringLiteral("rightOffset")).toDouble(0.10));
            steerRy = 0.5 * (obj.value(QStringLiteral("upOffset")).toDouble(0.20)
                           + obj.value(QStringLiteral("downOffset")).toDouble(0.18));
            continue;
        }
        if (type != QStringLiteral("KMT_CLICK")
            && type != QStringLiteral("KMT_CLICK_TWICE")
            && type != QStringLiteral("KMT_DRAG")) {
            continue;
        }
        ++totalButtons;

        const QString comment = obj.value(QStringLiteral("comment")).toString();
        const QString rawKey = obj.value(QStringLiteral("key")).toString();
        const QString shortLbl = UniversalInput::shortLabelFromKeymapName(rawKey);
        const bool switchMap = obj.value(QStringLiteral("switchMap")).toBool(false);
        const QJsonObject posObj = (type == QStringLiteral("KMT_DRAG"))
            ? obj.value(QStringLiteral("startPos")).toObject()
            : obj.value(QStringLiteral("pos")).toObject();
        const double px = posObj.value(QStringLiteral("x")).toDouble(0.5);
        const double py = posObj.value(QStringLiteral("y")).toDouble(0.5);
        const QJsonObject endPosObj = obj.value(QStringLiteral("endPos")).toObject();
        const double ex = endPosObj.contains(QStringLiteral("x")) ? endPosObj.value(QStringLiteral("x")).toDouble(px) : px;
        const double ey = endPosObj.contains(QStringLiteral("y")) ? endPosObj.value(QStringLiteral("y")).toDouble(qBound(0.05, py - 0.14, 0.95))
                                                                  : qBound(0.05, py - 0.14, 0.95);

        QString modeCode = QStringLiteral("CLICK");
        QString modeLabel = QStringLiteral("● Tap");
        QColor modeColor(QStringLiteral("#38BDF8"));
        if (type == QStringLiteral("KMT_CLICK_TWICE")) {
            modeCode = QStringLiteral("DOUBLE");
            modeLabel = QStringLiteral("◎ 2× Tap");
            modeColor = QColor(QStringLiteral("#A78BFA"));
        } else if (type == QStringLiteral("KMT_DRAG")) {
            modeCode = QStringLiteral("DRAG");
            modeLabel = QStringLiteral("↗ Swipe/Drag");
            modeColor = QColor(QStringLiteral("#FBBF24"));
        } else if (switchMap) {
            modeCode = QStringLiteral("SWITCH");
            modeLabel = QStringLiteral("⇄ Toggle Kursor");
            modeColor = QColor(QStringLiteral("#34D399"));
        }

        const QString displayComment = comment.isEmpty() ? shortLbl : comment;

        KeymapRadarNode rn;
        rn.jsonIndex = i;
        rn.comment = displayComment;
        rn.keyLabel = shortLbl;
        rn.modeCode = modeCode;
        rn.pos = QPointF(px, py);
        rn.endPos = QPointF(ex, ey);
        radarNodes.push_back(rn);

        if (typeFilter != QStringLiteral("ALL") && modeCode != typeFilter) {
            continue;
        }
        if (!searchQ.isEmpty()) {
            const bool match = displayComment.toLower().contains(searchQ)
                || rawKey.toLower().contains(searchQ)
                || shortLbl.toLower().contains(searchQ)
                || modeLabel.toLower().contains(searchQ);
            if (!match) continue;
        }

        const int row = m_keymapNodesTable->rowCount();
        m_keymapNodesTable->insertRow(row);
        ++shownButtons;
        if (i == prevSelectedJsonIdx) {
            restoreRow = row;
        }

        auto *c0 = new QTableWidgetItem(displayComment);
        c0->setFont(boldFont);
        c0->setData(Qt::UserRole, i); // exact index in keyMapNodes JSON array
        c0->setData(Qt::UserRole + 1, QPointF(px, py));
        c0->setData(Qt::UserRole + 2, QPointF(ex, ey));

        auto *c1 = new QTableWidgetItem(QStringLiteral("[ %1 ]  %2").arg(shortLbl, rawKey));
        c1->setFont(boldFont);
        c1->setForeground(QBrush(QColor(QStringLiteral("#38BDF8"))));
        c1->setData(Qt::UserRole, rawKey);

        auto *c2 = new QTableWidgetItem(modeLabel);
        c2->setFont(boldFont);
        c2->setForeground(QBrush(modeColor));
        c2->setData(Qt::UserRole, modeCode);

        const QString coordText = (modeCode == QStringLiteral("DRAG"))
            ? QStringLiteral("(%1, %2 → %3, %4)").arg(px, 0, 'f', 3).arg(py, 0, 'f', 3).arg(ex, 0, 'f', 3).arg(ey, 0, 'f', 3)
            : QStringLiteral("(%1, %2)").arg(px, 0, 'f', 3).arg(py, 0, 'f', 3);
        auto *c3 = new QTableWidgetItem(coordText);
        c3->setFont(monoFont);
        c3->setTextAlignment(Qt::AlignVCenter | Qt::AlignRight);

        m_keymapNodesTable->setItem(row, 0, c0);
        m_keymapNodesTable->setItem(row, 1, c1);
        m_keymapNodesTable->setItem(row, 2, c2);
        m_keymapNodesTable->setItem(row, 3, c3);
    }

    if (m_kmCountBadge) {
        m_kmCountBadge->setText((shownButtons == totalButtons)
            ? QStringLiteral("%1 Tombol Aktif").arg(totalButtons)
            : QStringLiteral("%1 / %2 Tombol").arg(shownButtons).arg(totalButtons));
    }
    if (m_keymapRadar) {
        m_keymapRadar->setSteerWheel(hasSteer, steerCenter, steerRx, steerRy);
        m_keymapRadar->setNodes(radarNodes);
        m_keymapRadar->setSelectedJsonIndex(restoreRow >= 0 ? prevSelectedJsonIdx : -1);
    }

    m_keymapNodesTable->blockSignals(false);
    if (restoreRow >= 0) {
        m_keymapNodesTable->selectRow(restoreRow);
    }
}

void Dialog::addOrUpdateKeymapNode(bool updateSelected)
{
    if (!ui->gameBox || !m_kmNodeKeyBtn || !m_kmNodeTypeBox) return;
    const QString fileName = ui->gameBox->currentText().trimmed();
    if (fileName.isEmpty()) return;

    const QString userPath = QDir(getKeyMapPath()).filePath(fileName);
    const QString readPath = QFileInfo::exists(userPath) ? userPath : QDir(getDefaultKeyMapPath()).filePath(fileName);
    QFile f(readPath);
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return;

    QJsonObject root = doc.object();
    QJsonArray nodes = root.value(QStringLiteral("keyMapNodes")).toArray();

    const QString rawKey = m_kmNodeKeyBtn->value().trimmed();
    if (rawKey.isEmpty()) return;
    const QString modeCode = m_kmNodeTypeBox->currentData().toString();
    QString comment = m_kmNodeCommentEdit ? m_kmNodeCommentEdit->text().trimmed() : QString();
    if (comment.isEmpty()) comment = QStringLiteral("Key ") + UniversalInput::shortLabelFromKeymapName(rawKey);
    const double px = m_kmNodeXSpin ? m_kmNodeXSpin->value() : 0.50;
    const double py = m_kmNodeYSpin ? m_kmNodeYSpin->value() : 0.50;

    QJsonObject nodeObj;
    nodeObj.insert(QStringLiteral("comment"), comment);
    nodeObj.insert(QStringLiteral("key"), rawKey);
    QJsonObject posObj;
    posObj.insert(QStringLiteral("x"), px);
    posObj.insert(QStringLiteral("y"), py);

    if (modeCode == QStringLiteral("DOUBLE")) {
        nodeObj.insert(QStringLiteral("type"), QStringLiteral("KMT_CLICK_TWICE"));
        nodeObj.insert(QStringLiteral("pos"), posObj);
    } else if (modeCode == QStringLiteral("DRAG")) {
        nodeObj.insert(QStringLiteral("type"), QStringLiteral("KMT_DRAG"));
        nodeObj.insert(QStringLiteral("startPos"), posObj);
        QJsonObject endPos;
        endPos.insert(QStringLiteral("x"), m_kmNodeEndXSpin ? m_kmNodeEndXSpin->value() : px);
        endPos.insert(QStringLiteral("y"), m_kmNodeEndYSpin ? m_kmNodeEndYSpin->value() : qBound(0.05, py - 0.14, 0.95));
        nodeObj.insert(QStringLiteral("endPos"), endPos);
        nodeObj.insert(QStringLiteral("dragSpeed"), 1.0);
    } else {
        nodeObj.insert(QStringLiteral("type"), QStringLiteral("KMT_CLICK"));
        nodeObj.insert(QStringLiteral("pos"), posObj);
        nodeObj.insert(QStringLiteral("switchMap"), modeCode == QStringLiteral("SWITCH"));
    }

    if (updateSelected) {
        const int row = m_keymapNodesTable ? m_keymapNodesTable->currentRow() : -1;
        if (row < 0) return;
        const int jsonIdx = m_keymapNodesTable->item(row, 0)->data(Qt::UserRole).toInt();
        if (jsonIdx < 0 || jsonIdx >= nodes.size()) return;
        nodes.replace(jsonIdx, nodeObj);
    } else {
        nodes.append(nodeObj);
    }

    root.insert(QStringLiteral("keyMapNodes"), nodes);
    QDir().mkpath(getKeyMapPath());
    QFile outF(userPath);
    if (!outF.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    outF.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    outF.close();

    refreshKeymapNodesTable();
    on_applyScriptBtn_clicked();
    outLog(QStringLiteral("[Keymap] Tombol '%1' (%2) disimpan ke %3, diterapkan, & disinkronkan ke HP!")
               .arg(comment, rawKey, fileName));
}

void Dialog::duplicateSelectedKeymapNode()
{
    if (!m_keymapNodesTable || !ui->gameBox) return;
    const int row = m_keymapNodesTable->currentRow();
    if (row < 0) return;
    const int jsonIdx = m_keymapNodesTable->item(row, 0)->data(Qt::UserRole).toInt();

    const QString fileName = ui->gameBox->currentText().trimmed();
    const QString userPath = QDir(getKeyMapPath()).filePath(fileName);
    const QString readPath = QFileInfo::exists(userPath) ? userPath : QDir(getDefaultKeyMapPath()).filePath(fileName);
    QFile f(readPath);
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return;

    QJsonObject root = doc.object();
    QJsonArray nodes = root.value(QStringLiteral("keyMapNodes")).toArray();
    if (jsonIdx < 0 || jsonIdx >= nodes.size()) return;

    QJsonObject copyObj = nodes.at(jsonIdx).toObject();
    const QString baseComment = copyObj.value(QStringLiteral("comment")).toString(QStringLiteral("Tombol"));
    copyObj.insert(QStringLiteral("comment"), baseComment + QStringLiteral(" (Copy)"));
    const QString posKey = (copyObj.value(QStringLiteral("type")).toString() == QStringLiteral("KMT_DRAG"))
        ? QStringLiteral("startPos")
        : QStringLiteral("pos");
    if (copyObj.contains(posKey)) {
        QJsonObject p = copyObj.value(posKey).toObject();
        p.insert(QStringLiteral("x"), qBound(0.02, p.value(QStringLiteral("x")).toDouble(0.5) + 0.025, 0.98));
        p.insert(QStringLiteral("y"), qBound(0.02, p.value(QStringLiteral("y")).toDouble(0.5) + 0.025, 0.98));
        copyObj.insert(posKey, p);
    }
    nodes.append(copyObj);
    root.insert(QStringLiteral("keyMapNodes"), nodes);

    QDir().mkpath(getKeyMapPath());
    QFile outF(userPath);
    if (!outF.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    outF.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    outF.close();

    refreshKeymapNodesTable();
    on_applyScriptBtn_clicked();
    outLog(QStringLiteral("[Keymap] Tombol '%1' berhasil diduplikasi di %2.").arg(baseComment, fileName));
}

void Dialog::deleteSelectedKeymapNode()
{
    if (!m_keymapNodesTable || !ui->gameBox) return;
    const int row = m_keymapNodesTable->currentRow();
    if (row < 0) return;
    const int jsonIdx = m_keymapNodesTable->item(row, 0)->data(Qt::UserRole).toInt();

    const QString fileName = ui->gameBox->currentText().trimmed();
    const QString userPath = QDir(getKeyMapPath()).filePath(fileName);
    const QString readPath = QFileInfo::exists(userPath) ? userPath : QDir(getDefaultKeyMapPath()).filePath(fileName);
    QFile f(readPath);
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return;

    QJsonObject root = doc.object();
    QJsonArray nodes = root.value(QStringLiteral("keyMapNodes")).toArray();
    if (jsonIdx < 0 || jsonIdx >= nodes.size()) return;
    nodes.removeAt(jsonIdx);
    root.insert(QStringLiteral("keyMapNodes"), nodes);

    QFile outF(userPath);
    if (!outF.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    outF.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    outF.close();

    refreshKeymapNodesTable();
    on_applyScriptBtn_clicked();
    outLog(QStringLiteral("[Keymap] Tombol terpilih dihapus dari %1 & disinkronkan ke HP.").arg(fileName));
}

void Dialog::startRemoteKeyCaptureForPhone()
{
    if (m_remoteCaptureActive) {
        m_remoteCaptureTimeout.start(10000);
        return;
    }
    m_remoteCaptureActive = true;
    qApp->installEventFilter(this);
    m_remoteCaptureTimeout.start(10000);
    outLog(QStringLiteral("[KeyCapture] Mode Tangkap Tombol HP aktif (10 dtk): tekan tombol keyboard, tombol mouse, atau scroll wheel di Desktop sekarang!"));
}

void Dialog::stopRemoteKeyCaptureForPhone()
{
    if (!m_remoteCaptureActive) return;
    m_remoteCaptureActive = false;
    m_remoteCaptureTimeout.stop();
    qApp->removeEventFilter(this);
}

bool Dialog::eventFilter(QObject *watched, QEvent *event)
{
    if (m_remoteCaptureActive && event) {
        QString keymapName;
        if (event->type() == QEvent::KeyPress) {
            auto *ke = static_cast<QKeyEvent *>(event);
            if (!ke->isAutoRepeat()) {
                if (ke->key() == Qt::Key_Escape) {
                    stopRemoteKeyCaptureForPhone();
                    outLog(QStringLiteral("[KeyCapture] Tangkap tombol untuk HP dibatalkan (Esc)."));
                    return true;
                }
                keymapName = UniversalInput::keymapNameFromQtKey(ke->key());
            }
        } else if (event->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent *>(event);
            keymapName = UniversalInput::keymapNameFromMouseButton(me->button());
        } else if (event->type() == QEvent::Wheel) {
            auto *we = static_cast<QWheelEvent *>(event);
            QPoint d = we->angleDelta();
            if (d.isNull()) d = we->pixelDelta();
            int dir = 0;
            if (std::abs(d.y()) >= std::abs(d.x())) {
                if (d.y() > 0) dir = 1;
                else if (d.y() < 0) dir = 2;
            } else {
                if (d.x() > 0) dir = 4;
                else if (d.x() < 0) dir = 3;
            }
            if (dir > 0) keymapName = UniversalInput::keymapNameFromWheelDir(dir);
        }

        if (!keymapName.isEmpty()) {
            stopRemoteKeyCaptureForPhone();
            const QString shortLbl = UniversalInput::shortLabelFromKeymapName(keymapName);
            if (m_overlayBridge) {
                m_overlayBridge->sendCapturedKeyToPhone(keymapName, shortLbl);
            }
            outLog(QStringLiteral("[KeyCapture] Tombol '%1' (%2) dikirim langsung ke Companion HP ✓").arg(shortLbl, keymapName));
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void Dialog::updateConnectionDoctorBadges()
{
    if (!ui) return;
    const QString serial = ui->serialBox ? ui->serialBox->currentText().trimmed() : QString();
    if (m_doctorAdbBadge) {
        m_doctorAdbBadge->setText(serial.isEmpty()
            ? QStringLiteral("ADB: Tidak Ada Perangkat")
            : QStringLiteral("ADB: %1 ✓").arg(serial));
    }
    if (m_doctorCompanionBadge) {
        m_doctorCompanionBadge->setText(m_companionInstalled
            ? QStringLiteral("Companion: %1 ✓").arg(m_companionVerText)
            : QStringLiteral("Companion: Belum Terpasang"));
    }
    if (m_doctorTunnelBadge) {
        const bool synced = (m_overlayBridge && m_overlayBridge->isConnected());
        m_doctorTunnelBadge->setText(synced
            ? QStringLiteral("USB Sync :27199: Terhubung ✓")
            : QStringLiteral("USB Sync :27199: Standby"));
    }
}

void Dialog::setupApplicationMenuBar()
{
#ifdef Q_OS_MACOS
    // Parentless QMenuBar integrates cleanly into the native macOS global top menu bar
    m_appMenuBar = new QMenuBar(nullptr);
#else
    m_appMenuBar = new QMenuBar(this);
    if (ui->verticalLayout_6) {
        ui->verticalLayout_6->insertWidget(0, m_appMenuBar);
    }
#endif

    QMenu *macroMenu = m_appMenuBar->addMenu(QStringLiteral("Mouse Macro"));
    QAction *openTabAct = macroMenu->addAction(QStringLiteral("⚡ Buka Tab Mouse Macro"));
    openTabAct->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+R")));
    connect(openTabAct, &QAction::triggered, this, [this]() { openNrtuiStudio(false); });

    QAction *popOutAct = macroMenu->addAction(QStringLiteral("⧉ Pop-Out Jendela Mouse Macro"));
    popOutAct->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+R")));
    connect(popOutAct, &QAction::triggered, this, [this]() { openNrtuiStudio(true); });

    macroMenu->addSeparator();
    m_menuArmAction = macroMenu->addAction(QStringLiteral("⚡ Arm Mouse Macro (F1)"));
    connect(m_menuArmAction, &QAction::triggered, this, []() {
        Recoil::RecoilEngine::instance().toggleArmed();
    });

    QAction *scopeAct = macroMenu->addAction(QStringLiteral("Cycle Scope Multiplier 1x–6x (F9)"));
    connect(scopeAct, &QAction::triggered, this, []() {
        Recoil::RecoilEngine::instance().cycleScope();
    });

    QAction *hudAct = macroMenu->addAction(QStringLiteral("Toggle In-Game Tactical Mini-HUD"));
    connect(hudAct, &QAction::triggered, this, []() {
        auto &eng = Recoil::RecoilEngine::instance();
        eng.setShowMiniHud(!eng.showMiniHud());
    });

    QMenu *compMenu = m_appMenuBar->addMenu(QStringLiteral("Companion HUD"));
    QAction *instCompAct = compMenu->addAction(QStringLiteral("⬇ Download & Install Companion APK (ADB)"));
    connect(instCompAct, &QAction::triggered, this, [this]() {
        const QString serial = ui->serialBox ? ui->serialBox->currentText().trimmed() : QString();
        if (m_companionInstaller) m_companionInstaller->installOrUpdateCompanion(serial, true);
    });
    QAction *openCompAct = compMenu->addAction(QStringLiteral("Buka Companion App di HP"));
    connect(openCompAct, &QAction::triggered, this, &Dialog::openPhoneOverlayApp);
    QAction *editCompAct = compMenu->addAction(QStringLiteral("✎ Live Edit Keymap di Layar HP"));
    connect(editCompAct, &QAction::triggered, this, &Dialog::triggerPhoneOverlayEdit);

    QMenu *helpMenu = m_appMenuBar->addMenu(QStringLiteral("QtScrcpy Plus"));
    QAction *showHubAct = helpMenu->addAction(QStringLiteral("Tampilkan Studio Hub Utama"));
    connect(showHubAct, &QAction::triggered, this, &Dialog::bringToFront);
    QAction *aboutAct = helpMenu->addAction(QStringLiteral("About QtScrcpy Plus & Check Updates..."));
    connect(aboutAct, &QAction::triggered, this, &Dialog::showAboutAndUpdateDialog);
}

void Dialog::openNrtuiStudio(bool popOut)
{
    if (!m_recoilStudio || !m_configTabs) return;

    if (m_nrtuiFloatingWindow) {
        if (!popOut) {
            m_nrtuiFloatingWindow->close();
            if (ui->useSingleModeCheck && ui->useSingleModeCheck->isChecked()) {
                ui->useSingleModeCheck->setChecked(false);
                on_useSingleModeCheck_clicked();
            }
            bringToFront();
            m_configTabs->setCurrentWidget(m_recoilStudio);
            return;
        }
        m_nrtuiFloatingWindow->show();
        m_nrtuiFloatingWindow->raise();
        m_nrtuiFloatingWindow->activateWindow();
        return;
    }

    if (!popOut) {
        if (ui->useSingleModeCheck && ui->useSingleModeCheck->isChecked()) {
            ui->useSingleModeCheck->setChecked(false);
            on_useSingleModeCheck_clicked();
        }
        bringToFront();
        m_configTabs->setCurrentWidget(m_recoilStudio);
        return;
    }

    const int tabIdx = m_configTabs->indexOf(m_recoilStudio);
    if (tabIdx >= 0) {
        m_configTabs->removeTab(tabIdx);
    }

    auto *win = new QDialog(nullptr, Qt::Window);
    win->setAttribute(Qt::WA_DeleteOnClose);
    win->setWindowTitle(QStringLiteral("QtScrcpy Plus — ⚡ Mouse Macro"));
    win->resize(1020, 620);

    auto *vlay = new QVBoxLayout(win);
    vlay->setContentsMargins(8, 8, 8, 8);
    vlay->setSpacing(6);

    auto *optRow = new QHBoxLayout();
    auto *topCheck = new QCheckBox(QStringLiteral("Selalu di Atas (Always on Top)"), win);
    connect(topCheck, &QCheckBox::toggled, win, [win](bool on) {
        win->setWindowFlag(Qt::WindowStaysOnTopHint, on);
        win->show();
        win->raise();
    });
    auto *dockBtn = new QPushButton(QStringLiteral("↙ Kembalikan ke Tab Utama"), win);
    dockBtn->setProperty("btnRole", "chip");
    connect(dockBtn, &QPushButton::clicked, win, &QDialog::close);
    optRow->addWidget(topCheck);
    optRow->addStretch();
    optRow->addWidget(dockBtn);
    vlay->addLayout(optRow);

    m_recoilStudio->setParent(win);
    m_recoilStudio->setPoppedOutState(true);
    m_recoilStudio->show();
    vlay->addWidget(m_recoilStudio, 1);

    m_nrtuiFloatingWindow = win;
    connect(win, &QDialog::finished, this, [this](int) {
        if (m_recoilStudio && m_configTabs && m_configTabs->indexOf(m_recoilStudio) < 0) {
            m_recoilStudio->setParent(m_configTabs);
            m_recoilStudio->setPoppedOutState(false);
            const int macroTabIdx = qMin(4, m_configTabs->count());
            m_configTabs->insertTab(macroTabIdx, m_recoilStudio, QStringLiteral("Macro"));
            m_configTabs->setCurrentWidget(m_recoilStudio);
        }
        m_nrtuiFloatingWindow = nullptr;
    });

    win->show();
    win->raise();
    win->activateWindow();
}

void Dialog::toggleNrtuiPopOut()
{
    openNrtuiStudio(m_nrtuiFloatingWindow.isNull());
}

void Dialog::showAboutAndUpdateDialog()
{
    auto *dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(QStringLiteral("About & Update Center — QtScrcpy Plus"));
    dlg->setMinimumWidth(470);

    auto *lay = new QVBoxLayout(dlg);
    lay->setContentsMargins(20, 18, 20, 18);
    lay->setSpacing(12);

    auto *headRow = new QHBoxLayout();
    auto *ic = new QLabel(dlg);
    QPixmap pix(QStringLiteral(":/image/tray/logo.png"));
    if (!pix.isNull()) ic->setPixmap(pix.scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    headRow->addWidget(ic);

    auto *tCol = new QVBoxLayout();
    auto *tLbl = new QLabel(QStringLiteral("QtScrcpy Plus v%1").arg(QCoreApplication::applicationVersion()), dlg);
    tLbl->setProperty("role", "title");
    auto *sLbl = new QLabel(QStringLiteral("Crafted by xDiego1st • All-in-One Android Gaming & Mouse Macro Hub"), dlg);
    sLbl->setProperty("role", "subtitle");
    tCol->addWidget(tLbl);
    tCol->addWidget(sLbl);
    headRow->addLayout(tCol, 1);
    lay->addLayout(headRow);

    auto *infoLbl = new QLabel(QStringLiteral(
        "<b>Ekosistem Terpadu v1.2.0:</b><br/>"
        "• Low-Latency Mirroring (VideoToolbox + Metal ARM64, 1280 / 100 Kbps Default, WASD 0-Drift, 360° Camera)<br/>"
        "• Manajer Tombol Keymap Studio + Interactive 16:9 Phone Screen Radar (All Keys, MB1–MB24, Scroll Wheel)<br/>"
        "• Built-in Mouse Macro (Auto Hybrid: Direct 0-Latency Touch + macOS Quartz CGEventTap Fusion)<br/>"
        "• Native USB Overlay Sync Bridge (:27199) &amp; Opt-In Companion APK Installer (Default Manual)<br/>"
        "• Android Companion App: <code>com.qtscrcpy.plus.companion</code> v1.1.0<br/><br/>"
        "<b>Repository:</b> <a href=\"https://github.com/xDiego1st/QtScrcpy-Plus\">https://github.com/xDiego1st/QtScrcpy-Plus</a>"),
        dlg);
    infoLbl->setOpenExternalLinks(true);
    infoLbl->setWordWrap(true);
    lay->addWidget(infoLbl);

    auto *updateStatusLbl = new QLabel(QStringLiteral("Klik 'Cek Update GitHub' untuk memeriksa rilis terbaru."), dlg);
    updateStatusLbl->setProperty("role", "badge");
    lay->addWidget(updateStatusLbl);

    auto *btnRow = new QHBoxLayout();
    auto *checkBtn = new QPushButton(QStringLiteral("Cek Update GitHub"), dlg);
    checkBtn->setProperty("btnRole", "primary");
    connect(checkBtn, &QPushButton::clicked, dlg, [this, updateStatusLbl, checkBtn]() {
        if (!m_companionInstaller) return;
        checkBtn->setEnabled(false);
        updateStatusLbl->setText(QStringLiteral("Memeriksa GitHub Releases..."));
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = connect(m_companionInstaller, &Companion::CompanionInstaller::releaseCheckFinished, updateStatusLbl,
                        [updateStatusLbl, checkBtn, conn](bool ok, const QString &tag, const QString &, const QString &) {
                            QObject::disconnect(*conn);
                            checkBtn->setEnabled(true);
                            if (ok && !tag.isEmpty()) {
                                updateStatusLbl->setText(QStringLiteral("Rilis GitHub Terbaru: %1 (Terpasang: v%2) ✓")
                                                             .arg(tag, QCoreApplication::applicationVersion()));
                            } else {
                                updateStatusLbl->setText(QStringLiteral("Tidak dapat terhubung ke GitHub Releases saat ini."));
                            }
                        });
        m_companionInstaller->checkLatestGithubRelease();
    });

    auto *repoBtn = new QPushButton(QStringLiteral("Buka GitHub Releases"), dlg);
    connect(repoBtn, &QPushButton::clicked, dlg, []() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/xDiego1st/QtScrcpy-Plus/releases")));
    });

    auto *closeBtn = new QPushButton(QStringLiteral("Tutup"), dlg);
    connect(closeBtn, &QPushButton::clicked, dlg, &QDialog::accept);

    btnRow->addWidget(checkBtn);
    btnRow->addWidget(repoBtn);
    btnRow->addStretch();
    btnRow->addWidget(closeBtn);
    lay->addLayout(btnRow);

    dlg->exec();
}

void Dialog::restoreMacTrackpadNow()
{
#ifdef Q_OS_MACOS
    QProcess::execute(QStringLiteral("defaults"),
                      {QStringLiteral("write"), QStringLiteral("com.apple.AppleMultitouchTrackpad"),
                       QStringLiteral("USBMouseStopsTrackpad"), QStringLiteral("-int"), QStringLiteral("0")});
    QProcess::execute(QStringLiteral("defaults"),
                      {QStringLiteral("write"), QStringLiteral("com.apple.driver.AppleBluetoothMultitouch.trackpad"),
                       QStringLiteral("USBMouseStopsTrackpad"), QStringLiteral("-int"), QStringLiteral("0")});
    QProcess::execute(QStringLiteral("/System/Library/PrivateFrameworks/SystemAdministration.framework/Resources/activateSettings"),
                      {QStringLiteral("-u")});
    outLog(QStringLiteral("[Trackpad] Trackpad macOS sudah dipulihkan ke normal (USBMouseStopsTrackpad=0)."));
#endif
}
