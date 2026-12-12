#ifndef RECOILSTUDIOWIDGET_H
#define RECOILSTUDIOWIDGET_H

#include <QMap>
#include <QVector>
#include <QWidget>
#include <functional>

#include "recoilconfig.h"
#include "recoilmodels.h"
#include "universalkey.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTimer;

namespace Recoil {

class SprayCanvasWidget;

class RecoilStudioWidget : public QWidget
{
    Q_OBJECT
public:
    explicit RecoilStudioWidget(QWidget *parent = nullptr);

    void onActiveKeymapChanged(const QString &keymapFileName);
    QString activePresetName() const;
    QString configPath() const { return m_store.configFilePath(); }
    void setPoppedOutState(bool poppedOut);
    void retranslateUi();

signals:
    void statusLogRequested(const QString &msg);
    void popOutToggleRequested();

private slots:
    void onTelemetryUpdated(const Recoil::RecoilTelemetry &snap);
    void onHotkeyAction(const QString &action, bool shiftHeld);
    void onPresetListSelectionChanged();
    void onParamEdited();
    void onStageTableChanged();

private:
    void buildUi();
    void bindI18n(std::function<void()> updater);
    void refreshPresetList(const QString &selectName = QString());
    void loadPresetIntoEditor(const RecoilPreset &preset);
    RecoilPreset readPresetFromEditor() const;
    void pushEditorToEngine();
    void refreshPredictedCanvas();
    void updateArmAndScopeBadges();
    void selectAdjacentPreset(int delta);
    void applyStageTemplate(const QString &templateName);
    void syncHotkeysToEngine();
    void syncPresetHotkeysToEngine();
    void updateCustomTriggerVisibility();
    void refreshMacPermissionUi();

    RecoilConfigStore m_store;
    QString m_currentPresetName;
    QString m_activeKeymapFile;
    bool m_updatingUi = false;
    bool m_isPoppedOut = false;
    QVector<std::function<void()>> m_i18nUpdaters;

    // Top bar
    QPushButton *m_armBtn = nullptr;
    QLabel *m_statePill = nullptr;
    QMap<QString, QPushButton *> m_scopeBtns;
    QDoubleSpinBox *m_globalSensSpin = nullptr;
    QComboBox *m_injectModeBox = nullptr;
    QCheckBox *m_miniHudCheck = nullptr;
    QPushButton *m_macPermBtn = nullptr;
    QPushButton *m_macTestCursorBtn = nullptr;
    QTimer *m_permRefreshTimer = nullptr;
    QPushButton *m_popOutBtn = nullptr;

    // Left armory
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_categoryFilterBox = nullptr;
    QListWidget *m_presetList = nullptr;
    QCheckBox *m_linkKeymapCheck = nullptr;
    QLabel *m_configPathLbl = nullptr;

    // Center tuning
    QLineEdit *m_presetDescEdit = nullptr;
    QComboBox *m_presetCategoryBox = nullptr;
    QPushButton *m_favoriteBtn = nullptr;
    QComboBox *m_triggerModeBox = nullptr;
    UniversalInput::KeyCaptureButton *m_customTriggerBtn = nullptr;
    UniversalInput::KeyCaptureButton *m_presetHotkeyBtn = nullptr;
    QDoubleSpinBox *m_offsetYSpin = nullptr;
    QDoubleSpinBox *m_offsetXSpin = nullptr;
    QDoubleSpinBox *m_delayMsSpin = nullptr;
    QLabel *m_hzBadgeLbl = nullptr;
    QSpinBox *m_smoothingSpin = nullptr;
    QDoubleSpinBox *m_startDelaySpin = nullptr;
    QDoubleSpinBox *m_maxBurstSpin = nullptr;
    QDoubleSpinBox *m_jitterXSpin = nullptr;
    QDoubleSpinBox *m_jitterYSpin = nullptr;
    QDoubleSpinBox *m_jitterDelaySpin = nullptr;

    // Multi-stage curve editor
    QGroupBox *m_stagesGroup = nullptr;
    QTableWidget *m_stageTable = nullptr;
    QComboBox *m_templateBox = nullptr;

    // Hotkeys (Universal Press-Any-Key / Mouse Recorder)
    QCheckBox *m_hotkeysEnabledCheck = nullptr;
    UniversalInput::KeyCaptureButton *m_hkArmBtn = nullptr;
    UniversalInput::KeyCaptureButton *m_hkNextBtn = nullptr;
    UniversalInput::KeyCaptureButton *m_hkPrevBtn = nullptr;
    UniversalInput::KeyCaptureButton *m_hkScopeBtn = nullptr;
    UniversalInput::KeyCaptureButton *m_hkDecBtn = nullptr;
    UniversalInput::KeyCaptureButton *m_hkIncBtn = nullptr;

    // Right visualizer & test pad
    SprayCanvasWidget *m_canvas = nullptr;
    QLabel *m_lmbBadge = nullptr;
    QLabel *m_rmbBadge = nullptr;
    QPushButton *m_testFireBtn = nullptr;
};

} // namespace Recoil

#endif // RECOILSTUDIOWIDGET_H
