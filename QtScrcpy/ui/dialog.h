#ifndef DIALOG_H
#define DIALOG_H

#include <QWidget>
#include <QPointer>
#include <QMessageBox>
#include <QMenu>
#include <QSystemTrayIcon>
#include <QListWidget>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <functional>


#include "adbprocess.h"
#include "../QtScrcpyCore/include/QtScrcpyCore.h"
#include "audio/audiooutput.h"
#include "presetconfigdialog.h"

namespace Ui
{
    class Widget;
}

class QYUVOpenGLWidget;
class QComboBox;
class QLineEdit;
class QCheckBox;
class QGroupBox;
class QPushButton;
class QSpinBox;
class QDoubleSpinBox;
class QLabel;
class QMenuBar;
class QProgressBar;
class QTableWidget;
class QTabWidget;
class QDialog;
class KeymapRadarWidget;
namespace UniversalInput { class KeyCaptureButton; }
namespace Recoil { class RecoilStudioWidget; }
namespace Companion { class CompanionInstaller; class OverlaySyncBridge; }
class Dialog : public QWidget
{
    Q_OBJECT

public:
    explicit Dialog(QWidget *parent = 0);
    ~Dialog();

    void outLog(const QString &log, bool newLine = true);
    bool filterLog(const QString &log);
    void getIPbyIp();
    // show the main window (e.g. when hidden in the tray) and give it focus
    void bringToFront();
    void openNrtuiStudio(bool popOut = false);
    void toggleNrtuiPopOut();
    bool exportDocumentationScreenshots(const QString &outDir);

private slots:
    void onDeviceConnected(bool success, const QString& serial, const QString& deviceName, const QSize& size);
    void onDeviceDisconnected(QString serial);

    void on_updateDevice_clicked();
    void on_startServerBtn_clicked();
    void on_stopServerBtn_clicked();
    void on_wirelessConnectBtn_clicked();
    void on_startAdbdBtn_clicked();
    void on_getIPBtn_clicked();
    void on_wirelessDisConnectBtn_clicked();
    void on_selectRecordPathBtn_clicked();
    void on_recordPathEdt_textChanged(const QString &arg1);
    void on_adbCommandBtn_clicked();
    void on_stopAdbBtn_clicked();
    void on_clearOut_clicked();
    void on_stopAllServerBtn_clicked();
    void on_refreshGameScriptBtn_clicked();
    void on_applyScriptBtn_clicked();
    void on_recordScreenCheck_clicked(bool checked);
    void on_usbConnectBtn_clicked();
    void on_wifiConnectBtn_clicked();
    void on_connectedPhoneList_itemDoubleClicked(QListWidgetItem *item);
    void on_updateNameBtn_clicked();
    void on_useSingleModeCheck_clicked();
    void on_serialBox_currentIndexChanged(const QString &arg1);

    void on_startAudioBtn_clicked();

    void on_stopAudioBtn_clicked();

    void on_installSndcpyBtn_clicked();

    void on_autoUpdatecheckBox_toggled(bool checked);

    void on_codecModeBox_currentIndexChanged(int index);
    void on_presetConfigBtn_clicked();

    void on_videoSourceBox_currentIndexChanged(int index);
    void on_refreshCameraBtn_clicked();

    void showIpEditMenu(const QPoint &pos);

private:
    bool checkAdbRun();
    void initUI();
    void updateBootConfig(bool toView = true);
    void execAdbCmd();
    void delayMs(int ms);
    QString getGameScript(const QString &fileName);
    void slotActivated(QSystemTrayIcon::ActivationReason reason);
    int findDeviceFromeSerialBox(bool wifi);
    quint32 getBitRate();
    const QString &getServerPath();
    void initAdvancedConfigUi(QWidget *parent);
    void loadAdvancedConfig();
    void saveAdvancedConfig(bool silent = false);
    void bindI18n(std::function<void()> updater);
    void retranslateUi();
    void openUserDirectory(const QString &path);
    void refreshApps();
    void updateVideoSourceUi();
    void updateNoVideoModeUi();
    void initAdvancedDisplayUi();
    void updateAdvancedDisplayUi();
    void loadIpHistory();
    void saveIpHistory(const QString &ip);
    void loadPortHistory();
    void savePortHistory(const QString &port);

    void showPortEditMenu(const QPoint &pos);
    void syncPresetLevelToUi();

    // Studio UI, Themes, Tooltips & 6-Tab Workspace Builders
    QWidget *createStudioHeaderUi();
    void polishAndReflowLayouts();
    void initGeneralTab(QWidget *parent);
    void initDisplayTab(QWidget *parent);
    void initKeymapTab(QWidget *parent);
    void initMobileTab(QWidget *parent);
    void initAdvancedTab(QWidget *parent);
    void setupRichTooltips();
    void applyUltraSmoothPhonePreset();
    void applyHdMirrorPreset();
    void loadKeymapTuningFromJson();
    void saveKeymapTuningToJson();
    void refreshMacMouseLinearButton();
    void toggleMacMouseLinear();
    void togglePhoneShowTouches();
    void openPhoneOverlayApp();
    void triggerPhoneOverlayEdit();
    void restoreMacTrackpadNow();
    void setupRecoilAndCompanionIntegration();
    void setupApplicationMenuBar();
    void showAboutAndUpdateDialog();
    void updateConnectionDoctorBadges();
    void refreshKeymapNodesTable();
    void addOrUpdateKeymapNode(bool updateSelected);
    void duplicateSelectedKeymapNode();
    void deleteSelectedKeymapNode();
    void resetKeymapNodeEditor();
    void syncRadarFromEditor();
    void startRemoteKeyCaptureForPhone();
    void stopRemoteKeyCaptureForPhone();
    QPointer<qsc::IDevice> findActiveGameDevice() const;

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    Ui::Widget *ui;
    qsc::AdbProcess m_adb;
    QSystemTrayIcon *m_hideIcon;
    QGroupBox *m_advancedDisplayGroup = nullptr;
    QComboBox *m_configLanguageBox = nullptr;
    QLineEdit *m_configTitleEdit = nullptr;
    QLineEdit *m_configPushPathEdit = nullptr;
    QSpinBox *m_configMaxFpsSpin = nullptr;
    QCheckBox *m_configRenderExpiredCheck = nullptr;
    QComboBox *m_configOpenGlBox = nullptr;
    QLineEdit *m_configServerPathEdit = nullptr;
    QLineEdit *m_configAdbPathEdit = nullptr;
    QLineEdit *m_configCodecOptionsEdit = nullptr;
    QLineEdit *m_configCodecNameEdit = nullptr;
    QComboBox *m_configLogLevelBox = nullptr;
    QComboBox *m_displayModeBox = nullptr;
    QLineEdit *m_displayIdEdit = nullptr;
    QLineEdit *m_newDisplayEdit = nullptr;
    QLineEdit *m_cropEdit = nullptr;
    QCheckBox *m_flexDisplayCheck = nullptr;
    QComboBox *m_displayImePolicyBox = nullptr;
    QCheckBox *m_vdSystemDecorationsCheck = nullptr;
    QCheckBox *m_vdDestroyContentCheck = nullptr;
    QCheckBox *m_keepActiveCheck = nullptr;
    QWidget *m_startAppRowWidget = nullptr;
    QComboBox *m_startAppBox = nullptr;
    QPushButton *m_refreshAppsBtn = nullptr;
    QMenu *m_menu;
    QAction *m_showWindow;
    QAction *m_quit;
    AudioOutput m_audioOutput;
    QTimer m_autoUpdatetimer;
    quint32 m_prevBitRate = 2000000;
    int m_prevMaxSizeIndex = 0;
    QPointer<PresetConfigDialog> m_presetDialog;

    // Emulator Pro UI controls
    QComboBox *m_themeBox = nullptr;
    QLabel *m_keymapFileBadge = nullptr;
    QDoubleSpinBox *m_sensXSpin = nullptr;
    QDoubleSpinBox *m_sensYSpin = nullptr;
    QDoubleSpinBox *m_anchorXSpin = nullptr;
    QDoubleSpinBox *m_anchorYSpin = nullptr;
    QDoubleSpinBox *m_wasdLeftSpin = nullptr;
    QDoubleSpinBox *m_wasdRightSpin = nullptr;
    QDoubleSpinBox *m_wasdUpSpin = nullptr;
    QDoubleSpinBox *m_wasdDownSpin = nullptr;
    QPushButton *m_mouseLinearBtn = nullptr;
    QPushButton *m_showTouchesBtn = nullptr;
    bool m_showTouchesOn = false;

    // QtScrcpy Plus: Native No-Recoil Studio + Companion Auto-Installer & Sync Bridge
    QTabWidget *m_configTabs = nullptr;
    QWidget *m_generalPage = nullptr;
    QWidget *m_displayPage = nullptr;
    QWidget *m_keymapPage = nullptr;
    QWidget *m_mobilePage = nullptr;
    QWidget *m_advancedPage = nullptr;
    QVector<std::function<void()>> m_i18nUpdaters;
    QMenuBar *m_appMenuBar = nullptr;
    QPointer<QDialog> m_nrtuiFloatingWindow;
    Recoil::RecoilStudioWidget *m_recoilStudio = nullptr;
    Companion::CompanionInstaller *m_companionInstaller = nullptr;
    Companion::OverlaySyncBridge *m_overlayBridge = nullptr;
    QPushButton *m_headerRecoilBtn = nullptr;
    QAction *m_menuArmAction = nullptr;
    QLabel *m_doctorAdbBadge = nullptr;
    QLabel *m_doctorCompanionBadge = nullptr;
    QLabel *m_doctorTunnelBadge = nullptr;
    QCheckBox *m_autoInstallCompanionCheck = nullptr;
    QCheckBox *m_noVideoCheck = nullptr;
    QLabel *m_noVideoDisplayBanner = nullptr;
    QProgressBar *m_companionProgressBar = nullptr;
    QLabel *m_companionStageLabel = nullptr;
    QPushButton *m_installCompanionBtn = nullptr;
    QPushButton *m_removeLegacyOverlayBtn = nullptr;
    bool m_companionInstalled = false;
    QString m_companionVerText;

    // Universal Keymap Button Manager, 16:9 Screen Radar & Remote Live Capture
    QSet<QString> m_connectedSerials;
    QLineEdit *m_kmSearchEdit = nullptr;
    QComboBox *m_kmFilterTypeBox = nullptr;
    QLabel *m_kmCountBadge = nullptr;
    QTableWidget *m_keymapNodesTable = nullptr;
    KeymapRadarWidget *m_keymapRadar = nullptr;
    QLineEdit *m_kmNodeCommentEdit = nullptr;
    QComboBox *m_kmNodeTypeBox = nullptr;
    UniversalInput::KeyCaptureButton *m_kmNodeKeyBtn = nullptr;
    QDoubleSpinBox *m_kmNodeXSpin = nullptr;
    QDoubleSpinBox *m_kmNodeYSpin = nullptr;
    QWidget *m_kmDragEndWidget = nullptr;
    QDoubleSpinBox *m_kmNodeEndXSpin = nullptr;
    QDoubleSpinBox *m_kmNodeEndYSpin = nullptr;
    bool m_remoteCaptureActive = false;
    QTimer m_remoteCaptureTimeout;
};

#endif // DIALOG_H
