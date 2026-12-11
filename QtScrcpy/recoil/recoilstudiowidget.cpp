#include "recoilstudiowidget.h"
#include "recoilengine.h"
#include "spraycanvaswidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cmath>

namespace Recoil {

RecoilStudioWidget::RecoilStudioWidget(QWidget *parent)
    : QWidget(parent)
{
    m_store.load();
    buildUi();

    auto &eng = RecoilEngine::instance();
    const auto &cfg = m_store.config();
    eng.setGlobalSens(cfg.settings.globalSens);
    eng.setActiveScope(cfg.settings.activeScope);
    eng.setDryRun(cfg.settings.dryRun);
    eng.setShowMiniHud(cfg.settings.showMiniHud);
    eng.setHotkeys(cfg.settings.hotkeys);

    connect(&eng, &RecoilEngine::telemetryUpdated, this, &RecoilStudioWidget::onTelemetryUpdated);
    connect(&eng, &RecoilEngine::hotkeyActionTriggered, this, &RecoilStudioWidget::onHotkeyAction);
    connect(&eng, &RecoilEngine::hudStateChanged, this, &RecoilStudioWidget::updateArmAndScopeBadges);

    refreshPresetList(cfg.settings.activePreset);
    updateArmAndScopeBadges();
}

QString RecoilStudioWidget::activePresetName() const
{
    return m_currentPresetName;
}

void RecoilStudioWidget::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(4, 4, 4, 4);
    outer->setSpacing(10);

    // === TOP TACTICAL STATUS BAR ===
    auto *topBar = new QFrame(this);
    topBar->setProperty("card", true);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(12, 8, 12, 8);
    topLayout->setSpacing(10);

    m_armBtn = new QPushButton(QStringLiteral("⚡ ARM ENGINE (F1)"), topBar);
    m_armBtn->setProperty("btnRole", "primary");
    m_armBtn->setMinimumWidth(165);
    connect(m_armBtn, &QPushButton::clicked, this, [this]() {
        RecoilEngine::instance().toggleArmed();
        emit statusLogRequested(RecoilEngine::instance().isArmed()
            ? QStringLiteral("[No-Recoil] Engine ARMED — aktif saat mode ~ + trigger ditekan.")
            : QStringLiteral("[No-Recoil] Engine STANDBY."));
    });
    topLayout->addWidget(m_armBtn);

    m_statePill = new QLabel(QStringLiteral("STANDBY"), topBar);
    m_statePill->setProperty("role", "badge");
    topLayout->addWidget(m_statePill);

    auto *scopeLbl = new QLabel(QStringLiteral("Scope:"), topBar);
    scopeLbl->setProperty("role", "subtitle");
    topLayout->addWidget(scopeLbl);

    for (const QString &sc : scopeList()) {
        auto *btn = new QPushButton(sc, topBar);
        btn->setProperty("btnRole", "chip");
        btn->setMinimumWidth(42);
        connect(btn, &QPushButton::clicked, this, [this, sc]() {
            RecoilEngine::instance().setActiveScope(sc);
            m_store.config().settings.activeScope = sc;
            m_store.save();
            refreshPredictedCanvas();
            updateArmAndScopeBadges();
        });
        m_scopeBtns.insert(sc, btn);
        topLayout->addWidget(btn);
    }

    auto *sensLbl = new QLabel(QStringLiteral("Sens:"), topBar);
    sensLbl->setProperty("role", "subtitle");
    topLayout->addWidget(sensLbl);

    m_globalSensSpin = new QDoubleSpinBox(topBar);
    m_globalSensSpin->setRange(0.10, 5.00);
    m_globalSensSpin->setSingleStep(0.05);
    m_globalSensSpin->setDecimals(2);
    m_globalSensSpin->setValue(m_store.config().settings.globalSens);
    m_globalSensSpin->setFixedWidth(74);
    connect(m_globalSensSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        RecoilEngine::instance().setGlobalSens(v);
        m_store.config().settings.globalSens = v;
        m_store.save();
        refreshPredictedCanvas();
    });
    topLayout->addWidget(m_globalSensSpin);

    m_injectModeBox = new QComboBox(topBar);
    m_injectModeBox->addItem(QStringLiteral("Direct Touch (0-Latency)"), false);
    m_injectModeBox->addItem(QStringLiteral("Dry-Run Simulation"), true);
    m_injectModeBox->setCurrentIndex(m_store.config().settings.dryRun ? 1 : 0);
    connect(m_injectModeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        const bool dry = (idx == 1);
        RecoilEngine::instance().setDryRun(dry);
        m_store.config().settings.dryRun = dry;
        m_store.save();
        updateArmAndScopeBadges();
    });
    topLayout->addWidget(m_injectModeBox);

    m_miniHudCheck = new QCheckBox(QStringLiteral("Mini-HUD"), topBar);
    m_miniHudCheck->setChecked(m_store.config().settings.showMiniHud);
    connect(m_miniHudCheck, &QCheckBox::toggled, this, [this](bool on) {
        RecoilEngine::instance().setShowMiniHud(on);
        m_store.config().settings.showMiniHud = on;
        m_store.save();
    });
    topLayout->addWidget(m_miniHudCheck);
    topLayout->addStretch();
    outer->addWidget(topBar);

    // === MAIN 3-COLUMN STUDIO BODY ===
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    // --- COLUMN 1: PRESET ARMORY ---
    auto *armoryBox = new QGroupBox(QStringLiteral("Preset Armory (~/.config/nrtui)"), splitter);
    auto *armoryLayout = new QVBoxLayout(armoryBox);
    armoryLayout->setSpacing(8);

    auto *filterRow = new QHBoxLayout();
    m_searchEdit = new QLineEdit(armoryBox);
    m_searchEdit->setPlaceholderText(QStringLiteral("Cari senjata / preset..."));
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { refreshPresetList(m_currentPresetName); });
    m_categoryFilterBox = new QComboBox(armoryBox);
    m_categoryFilterBox->addItems({QStringLiteral("All"), QStringLiteral("Favorites"),
                                   QStringLiteral("AR"), QStringLiteral("SMG"), QStringLiteral("LMG"),
                                   QStringLiteral("DMR"), QStringLiteral("Mobile"), QStringLiteral("General")});
    m_categoryFilterBox->setFixedWidth(96);
    connect(m_categoryFilterBox, &QComboBox::currentTextChanged, this, [this]() {
        refreshPresetList(m_currentPresetName);
    });
    filterRow->addWidget(m_searchEdit, 1);
    filterRow->addWidget(m_categoryFilterBox);
    armoryLayout->addLayout(filterRow);

    m_presetList = new QListWidget(armoryBox);
    m_presetList->setMinimumWidth(205);
    connect(m_presetList, &QListWidget::currentItemChanged, this, &RecoilStudioWidget::onPresetListSelectionChanged);
    armoryLayout->addWidget(m_presetList, 1);

    m_linkKeymapCheck = new QCheckBox(QStringLiteral("Auto-Link ke Keymap Aktif"), armoryBox);
    m_linkKeymapCheck->setToolTip(QStringLiteral(
        "Saat profil keymap dipilih di Start Config, preset senjata ini otomatis ikut aktif."));
    connect(m_linkKeymapCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_updatingUi || m_activeKeymapFile.isEmpty() || m_currentPresetName.isEmpty()) return;
        if (checked) {
            m_store.config().keymapLinks.insert(m_activeKeymapFile, m_currentPresetName);
            emit statusLogRequested(QStringLiteral("[No-Recoil] Keymap '%1' dikaitkan ke preset '%2'.")
                                        .arg(m_activeKeymapFile, m_currentPresetName));
        } else {
            m_store.config().keymapLinks.remove(m_activeKeymapFile);
        }
        m_store.save();
    });
    armoryLayout->addWidget(m_linkKeymapCheck);

    auto *crudGrid = new QGridLayout();
    crudGrid->setSpacing(6);
    auto *saveBtn = new QPushButton(QStringLiteral("Simpan"), armoryBox);
    saveBtn->setProperty("btnRole", "success");
    connect(saveBtn, &QPushButton::clicked, this, [this]() {
        RecoilPreset p = readPresetFromEditor();
        m_store.savePreset(p);
        m_store.config().settings.activePreset = p.name;
        m_store.save();
        refreshPresetList(p.name);
        emit statusLogRequested(QStringLiteral("[No-Recoil] Preset '%1' disimpan ke settings.json.").arg(p.name));
    });

    auto *newBtn = new QPushButton(QStringLiteral("+ Baru"), armoryBox);
    connect(newBtn, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, QStringLiteral("Preset Baru"), QStringLiteral("Nama preset senjata:"),
            QLineEdit::Normal, QStringLiteral("Custom AR"), &ok).trimmed();
        if (!ok || name.isEmpty()) return;
        RecoilPreset p = readPresetFromEditor();
        p.name = name;
        m_store.savePreset(p);
        m_store.config().settings.activePreset = name;
        m_store.save();
        refreshPresetList(name);
    });

    auto *dupBtn = new QPushButton(QStringLiteral("Duplikat"), armoryBox);
    connect(dupBtn, &QPushButton::clicked, this, [this]() {
        RecoilPreset p = readPresetFromEditor();
        QString copyName = p.name + QStringLiteral(" Copy");
        int n = 2;
        while (m_store.config().presets.contains(copyName)) {
            copyName = QStringLiteral("%1 Copy %2").arg(p.name).arg(n++);
        }
        p.name = copyName;
        m_store.savePreset(p);
        refreshPresetList(copyName);
    });

    auto *delBtn = new QPushButton(QStringLiteral("Hapus"), armoryBox);
    delBtn->setProperty("btnRole", "danger");
    connect(delBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentPresetName == QStringLiteral("default")) {
            QMessageBox::information(this, QStringLiteral("Info"), QStringLiteral("Preset 'default' tidak dapat dihapus."));
            return;
        }
        if (m_store.deletePreset(m_currentPresetName)) {
            refreshPresetList(QStringLiteral("default"));
        }
    });

    auto *importBtn = new QPushButton(QStringLiteral("Import"), armoryBox);
    connect(importBtn, &QPushButton::clicked, this, [this]() {
        const QString fp = QFileDialog::getOpenFileName(this, QStringLiteral("Import Preset JSON"), QString(), QStringLiteral("JSON (*.json)"));
        if (fp.isEmpty()) return;
        QString imported;
        if (m_store.importPresetFromFile(fp, imported)) {
            refreshPresetList(imported);
            emit statusLogRequested(QStringLiteral("[No-Recoil] Imported preset '%1'.").arg(imported));
        }
    });

    auto *exportBtn = new QPushButton(QStringLiteral("Export"), armoryBox);
    connect(exportBtn, &QPushButton::clicked, this, [this]() {
        const RecoilPreset p = readPresetFromEditor();
        const QString fp = QFileDialog::getSaveFileName(this, QStringLiteral("Export Preset JSON"),
                                                        p.name + QStringLiteral(".json"), QStringLiteral("JSON (*.json)"));
        if (!fp.isEmpty() && m_store.exportPresetToFile(p, fp)) {
            emit statusLogRequested(QStringLiteral("[No-Recoil] Exported '%1'.").arg(p.name));
        }
    });

    crudGrid->addWidget(saveBtn, 0, 0);
    crudGrid->addWidget(newBtn, 0, 1);
    crudGrid->addWidget(dupBtn, 1, 0);
    crudGrid->addWidget(delBtn, 1, 1);
    crudGrid->addWidget(importBtn, 2, 0);
    crudGrid->addWidget(exportBtn, 2, 1);
    armoryLayout->addLayout(crudGrid);

    m_configPathLbl = new QLabel(m_store.configFilePath(), armoryBox);
    m_configPathLbl->setProperty("role", "hint");
    m_configPathLbl->setWordWrap(true);
    armoryLayout->addWidget(m_configPathLbl);

    // --- COLUMN 2: PRECISION TUNING + MULTI-STAGE + HOTKEYS ---
    auto *centerScroll = new QScrollArea(splitter);
    centerScroll->setWidgetResizable(true);
    centerScroll->setFrameShape(QFrame::NoFrame);
    auto *centerHost = new QWidget(centerScroll);
    auto *centerLayout = new QVBoxLayout(centerHost);
    centerLayout->setContentsMargins(4, 0, 6, 4);
    centerLayout->setSpacing(10);

    // Core tuning group
    auto *tuneBox = new QGroupBox(QStringLiteral("Precision Recoil Tuning"), centerHost);
    auto *tuneGrid = new QGridLayout(tuneBox);
    tuneGrid->setHorizontalSpacing(10);
    tuneGrid->setVerticalSpacing(8);

    auto *metaRow = new QHBoxLayout();
    m_presetCategoryBox = new QComboBox(tuneBox);
    m_presetCategoryBox->setEditable(true);
    m_presetCategoryBox->addItems({QStringLiteral("General"), QStringLiteral("AR"), QStringLiteral("SMG"),
                                   QStringLiteral("LMG"), QStringLiteral("DMR"), QStringLiteral("Mobile")});
    m_presetCategoryBox->setFixedWidth(96);
    m_presetDescEdit = new QLineEdit(tuneBox);
    m_presetDescEdit->setPlaceholderText(QStringLiteral("Deskripsi senjata / attachment..."));
    m_favoriteBtn = new QPushButton(QStringLiteral("☆ Star"), tuneBox);
    m_favoriteBtn->setCheckable(true);
    m_favoriteBtn->setFixedWidth(74);
    connect(m_favoriteBtn, &QPushButton::toggled, this, [this](bool fav) {
        m_favoriteBtn->setText(fav ? QStringLiteral("★ Fav") : QStringLiteral("☆ Star"));
        onParamEdited();
    });
    metaRow->addWidget(m_presetCategoryBox);
    metaRow->addWidget(m_presetDescEdit, 1);
    metaRow->addWidget(m_favoriteBtn);
    tuneGrid->addLayout(metaRow, 0, 0, 1, 4);

    m_triggerModeBox = new QComboBox(tuneBox);
    m_triggerModeBox->addItem(QStringLiteral("ADS + Fire (RMB + LMB)"), QStringLiteral("lmb_ads"));
    m_triggerModeBox->addItem(QStringLiteral("Left Click Only (LMB)"), QStringLiteral("lmb"));
    m_triggerModeBox->addItem(QStringLiteral("Right Click Only (RMB)"), QStringLiteral("rmb"));
    m_triggerModeBox->addItem(QStringLiteral("Side Button 4 (MB4)"), QStringLiteral("mb4"));
    m_triggerModeBox->addItem(QStringLiteral("Side Button 5 (MB5)"), QStringLiteral("mb5"));
    m_triggerModeBox->addItem(QStringLiteral("Always Active (Test)"), QStringLiteral("always"));

    auto makeDbl = [tuneBox](double lo, double hi, double step, int dec) {
        auto *sp = new QDoubleSpinBox(tuneBox);
        sp->setRange(lo, hi);
        sp->setSingleStep(step);
        sp->setDecimals(dec);
        return sp;
    };

    m_offsetYSpin = makeDbl(-40.0, 40.0, 0.1, 2);
    m_offsetXSpin = makeDbl(-40.0, 40.0, 0.1, 2);
    m_delayMsSpin = makeDbl(1.0, 250.0, 1.0, 1);
    m_hzBadgeLbl = new QLabel(QStringLiteral("100 Hz"), tuneBox);
    m_hzBadgeLbl->setProperty("role", "badge");

    m_smoothingSpin = new QSpinBox(tuneBox);
    m_smoothingSpin->setRange(1, 8);
    m_startDelaySpin = makeDbl(0.0, 1000.0, 10.0, 0);
    m_maxBurstSpin = makeDbl(0.0, 15000.0, 100.0, 0);
    m_jitterXSpin = makeDbl(0.0, 5.0, 0.05, 2);
    m_jitterYSpin = makeDbl(0.0, 5.0, 0.05, 2);
    m_jitterDelaySpin = makeDbl(0.0, 50.0, 1.0, 1);

    tuneGrid->addWidget(new QLabel(QStringLiteral("Trigger Mode:"), tuneBox), 1, 0);
    tuneGrid->addWidget(m_triggerModeBox, 1, 1, 1, 2);
    tuneGrid->addWidget(m_hzBadgeLbl, 1, 3);

    tuneGrid->addWidget(new QLabel(QStringLiteral("Vertical Pull (Y):"), tuneBox), 2, 0);
    tuneGrid->addWidget(m_offsetYSpin, 2, 1);
    tuneGrid->addWidget(new QLabel(QStringLiteral("Horizontal (X):"), tuneBox), 2, 2);
    tuneGrid->addWidget(m_offsetXSpin, 2, 3);

    tuneGrid->addWidget(new QLabel(QStringLiteral("Tick Delay (ms):"), tuneBox), 3, 0);
    tuneGrid->addWidget(m_delayMsSpin, 3, 1);
    tuneGrid->addWidget(new QLabel(QStringLiteral("Smoothing (1–8x):"), tuneBox), 3, 2);
    tuneGrid->addWidget(m_smoothingSpin, 3, 3);

    tuneGrid->addWidget(new QLabel(QStringLiteral("Start Delay (ms):"), tuneBox), 4, 0);
    tuneGrid->addWidget(m_startDelaySpin, 4, 1);
    tuneGrid->addWidget(new QLabel(QStringLiteral("Max Burst (ms):"), tuneBox), 4, 2);
    tuneGrid->addWidget(m_maxBurstSpin, 4, 3);

    tuneGrid->addWidget(new QLabel(QStringLiteral("Humanize Jitter X/Y:"), tuneBox), 5, 0);
    auto *jitRow = new QHBoxLayout();
    jitRow->addWidget(m_jitterXSpin);
    jitRow->addWidget(m_jitterYSpin);
    tuneGrid->addLayout(jitRow, 5, 1);
    tuneGrid->addWidget(new QLabel(QStringLiteral("Jitter Timing %:"), tuneBox), 5, 2);
    tuneGrid->addWidget(m_jitterDelaySpin, 5, 3);

    for (QDoubleSpinBox *sp : {m_offsetYSpin, m_offsetXSpin, m_delayMsSpin, m_startDelaySpin,
                               m_maxBurstSpin, m_jitterXSpin, m_jitterYSpin, m_jitterDelaySpin}) {
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &RecoilStudioWidget::onParamEdited);
    }
    connect(m_smoothingSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &RecoilStudioWidget::onParamEdited);
    connect(m_triggerModeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &RecoilStudioWidget::onParamEdited);
    connect(m_presetCategoryBox, &QComboBox::currentTextChanged, this, &RecoilStudioWidget::onParamEdited);
    connect(m_presetDescEdit, &QLineEdit::editingFinished, this, &RecoilStudioWidget::onParamEdited);

    centerLayout->addWidget(tuneBox);

    // Multi-Stage Spray Curve Editor
    m_stagesGroup = new QGroupBox(QStringLiteral("Multi-Stage Spray Curve Editor"), centerHost);
    m_stagesGroup->setCheckable(true);
    m_stagesGroup->setChecked(false);
    connect(m_stagesGroup, &QGroupBox::toggled, this, &RecoilStudioWidget::onParamEdited);
    auto *stLayout = new QVBoxLayout(m_stagesGroup);
    stLayout->setSpacing(8);

    auto *tplRow = new QHBoxLayout();
    m_templateBox = new QComboBox(m_stagesGroup);
    const auto templates = RecoilConfigStore::stageTemplates();
    for (auto it = templates.constBegin(); it != templates.constEnd(); ++it) {
        m_templateBox->addItem(it.key());
    }
    auto *applyTplBtn = new QPushButton(QStringLiteral("Apply Template"), m_stagesGroup);
    connect(applyTplBtn, &QPushButton::clicked, this, [this]() {
        applyStageTemplate(m_templateBox->currentText());
    });
    auto *addStageBtn = new QPushButton(QStringLiteral("+ Stage"), m_stagesGroup);
    connect(addStageBtn, &QPushButton::clicked, this, [this]() {
        m_updatingUi = true;
        const int r = m_stageTable->rowCount();
        m_stageTable->insertRow(r);
        m_stageTable->setItem(r, 0, new QTableWidgetItem(QStringLiteral("400")));
        m_stageTable->setItem(r, 1, new QTableWidgetItem(QStringLiteral("0.0")));
        m_stageTable->setItem(r, 2, new QTableWidgetItem(QStringLiteral("2.5")));
        m_stageTable->setItem(r, 3, new QTableWidgetItem(QStringLiteral("10")));
        m_updatingUi = false;
        onStageTableChanged();
    });
    auto *remStageBtn = new QPushButton(QStringLiteral("- Stage"), m_stagesGroup);
    connect(remStageBtn, &QPushButton::clicked, this, [this]() {
        int r = m_stageTable->currentRow();
        if (r < 0) r = m_stageTable->rowCount() - 1;
        if (r >= 0) {
            m_stageTable->removeRow(r);
            onStageTableChanged();
        }
    });
    tplRow->addWidget(m_templateBox, 1);
    tplRow->addWidget(applyTplBtn);
    tplRow->addWidget(addStageBtn);
    tplRow->addWidget(remStageBtn);
    stLayout->addLayout(tplRow);

    m_stageTable = new QTableWidget(0, 4, m_stagesGroup);
    m_stageTable->setHorizontalHeaderLabels({QStringLiteral("Duration (ms)"), QStringLiteral("Offset X"),
                                             QStringLiteral("Offset Y"), QStringLiteral("Delay (ms)")});
    m_stageTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_stageTable->setMinimumHeight(110);
    m_stageTable->setMaximumHeight(165);
    connect(m_stageTable, &QTableWidget::cellChanged, this, &RecoilStudioWidget::onStageTableChanged);
    stLayout->addWidget(m_stageTable);
    centerLayout->addWidget(m_stagesGroup);

    // Hotkey Bindings
    auto *hkBox = new QGroupBox(QStringLiteral("Global & In-Game Hotkeys"), centerHost);
    auto *hkGrid = new QGridLayout(hkBox);
    hkGrid->setSpacing(6);

    m_hotkeysEnabledCheck = new QCheckBox(QStringLiteral("Aktifkan Global Hotkeys"), hkBox);
    m_hotkeysEnabledCheck->setChecked(m_store.config().settings.hotkeys.enabled);
    connect(m_hotkeysEnabledCheck, &QCheckBox::toggled, this, &RecoilStudioWidget::syncHotkeysToEngine);
    hkGrid->addWidget(m_hotkeysEnabledCheck, 0, 0, 1, 4);

    auto makeHkBox = [&](const QString &curVal) {
        auto *cb = new QComboBox(hkBox);
        cb->addItems(hotkeyChoices());
        const int idx = cb->findText(curVal, Qt::MatchFixedString);
        cb->setCurrentIndex(idx >= 0 ? idx : 0);
        connect(cb, &QComboBox::currentTextChanged, this, &RecoilStudioWidget::syncHotkeysToEngine);
        return cb;
    };

    const auto &hk = m_store.config().settings.hotkeys;
    m_hkArmBox = makeHkBox(hk.toggleArm);
    m_hkScopeBox = makeHkBox(hk.cycleScope);
    m_hkPrevBox = makeHkBox(hk.prevPreset);
    m_hkNextBox = makeHkBox(hk.nextPreset);
    m_hkDecBox = makeHkBox(hk.downDec);
    m_hkIncBox = makeHkBox(hk.downInc);

    hkGrid->addWidget(new QLabel(QStringLiteral("Arm/Disarm:"), hkBox), 1, 0);
    hkGrid->addWidget(m_hkArmBox, 1, 1);
    hkGrid->addWidget(new QLabel(QStringLiteral("Cycle Scope:"), hkBox), 1, 2);
    hkGrid->addWidget(m_hkScopeBox, 1, 3);

    hkGrid->addWidget(new QLabel(QStringLiteral("Prev Preset:"), hkBox), 2, 0);
    hkGrid->addWidget(m_hkPrevBox, 2, 1);
    hkGrid->addWidget(new QLabel(QStringLiteral("Next Preset:"), hkBox), 2, 2);
    hkGrid->addWidget(m_hkNextBox, 2, 3);

    hkGrid->addWidget(new QLabel(QStringLiteral("Pull Y - :"), hkBox), 3, 0);
    hkGrid->addWidget(m_hkDecBox, 3, 1);
    hkGrid->addWidget(new QLabel(QStringLiteral("Pull Y + :"), hkBox), 3, 2);
    hkGrid->addWidget(m_hkIncBox, 3, 3);

    centerLayout->addWidget(hkBox);
    centerLayout->addStretch();
    centerScroll->setWidget(centerHost);

    // --- COLUMN 3: 2D SPRAY VISUALIZER & INTERACTIVE TEST PAD ---
    auto *vizBox = new QGroupBox(QStringLiteral("Live Visualizer & Test Pad"), splitter);
    auto *vizLayout = new QVBoxLayout(vizBox);
    vizLayout->setSpacing(8);

    m_canvas = new SprayCanvasWidget(vizBox);
    vizLayout->addWidget(m_canvas, 1);

    auto *ioRow = new QHBoxLayout();
    m_lmbBadge = new QLabel(QStringLiteral("LMB: OFF"), vizBox);
    m_lmbBadge->setProperty("role", "badge");
    m_rmbBadge = new QLabel(QStringLiteral("RMB: OFF"), vizBox);
    m_rmbBadge->setProperty("role", "badge");
    ioRow->addWidget(m_lmbBadge);
    ioRow->addWidget(m_rmbBadge);
    ioRow->addStretch();
    vizLayout->addLayout(ioRow);

    auto *padRow = new QHBoxLayout();
    m_testFireBtn = new QPushButton(QStringLiteral("🎯 Hold to Simulate Fire"), vizBox);
    m_testFireBtn->setProperty("btnRole", "primary");
    connect(m_testFireBtn, &QPushButton::pressed, this, []() {
        RecoilEngine::instance().setVirtualFire(true);
    });
    connect(m_testFireBtn, &QPushButton::released, this, []() {
        RecoilEngine::instance().setVirtualFire(false);
    });

    auto *resetBtn = new QPushButton(QStringLiteral("Reset"), vizBox);
    connect(resetBtn, &QPushButton::clicked, this, []() {
        RecoilEngine::instance().resetTelemetry();
    });
    padRow->addWidget(m_testFireBtn, 1);
    padRow->addWidget(resetBtn);
    vizLayout->addLayout(padRow);

    splitter->addWidget(armoryBox);
    splitter->addWidget(centerScroll);
    splitter->addWidget(vizBox);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 4);
    splitter->setStretchFactor(2, 3);
    outer->addWidget(splitter, 1);
}

void RecoilStudioWidget::refreshPresetList(const QString &selectName)
{
    m_updatingUi = true;
    m_presetList->clear();
    const QStringList names = m_store.orderedPresetNames(
        m_searchEdit ? m_searchEdit->text() : QString(),
        m_categoryFilterBox ? m_categoryFilterBox->currentText() : QString()
    );

    int targetRow = 0;
    for (int i = 0; i < names.size(); ++i) {
        const RecoilPreset p = m_store.getPreset(names.at(i));
        const QString prefix = p.favorite ? QStringLiteral("★ ") : QStringLiteral("  ");
        auto *item = new QListWidgetItem(
            QStringLiteral("%1%2  [%3]").arg(prefix, p.name, p.category), m_presetList);
        item->setData(Qt::UserRole, p.name);
        if (p.name == selectName) {
            targetRow = i;
        }
    }
    m_updatingUi = false;

    if (m_presetList->count() > 0) {
        m_presetList->setCurrentRow(targetRow);
        onPresetListSelectionChanged();
    }
}

void RecoilStudioWidget::onPresetListSelectionChanged()
{
    if (m_updatingUi) return;
    QListWidgetItem *item = m_presetList->currentItem();
    if (!item) return;
    const QString name = item->data(Qt::UserRole).toString();
    if (name.isEmpty()) return;

    m_currentPresetName = name;
    m_store.config().settings.activePreset = name;
    m_store.save();

    loadPresetIntoEditor(m_store.getPreset(name));
    pushEditorToEngine();
}

void RecoilStudioWidget::loadPresetIntoEditor(const RecoilPreset &p)
{
    m_updatingUi = true;
    m_presetCategoryBox->setCurrentText(p.category);
    m_presetDescEdit->setText(p.description);
    m_favoriteBtn->setChecked(p.favorite);
    m_favoriteBtn->setText(p.favorite ? QStringLiteral("★ Fav") : QStringLiteral("☆ Star"));

    int trigIdx = m_triggerModeBox->findData(p.triggerMode);
    m_triggerModeBox->setCurrentIndex(trigIdx >= 0 ? trigIdx : 0);

    m_offsetYSpin->setValue(p.offsetY);
    m_offsetXSpin->setValue(p.offsetX);
    m_delayMsSpin->setValue(p.effectiveDelayMs());
    m_hzBadgeLbl->setText(QStringLiteral("%1 Hz").arg(qRound(p.frequencyHz())));
    m_smoothingSpin->setValue(p.smoothing);
    m_startDelaySpin->setValue(p.startDelayMs);
    m_maxBurstSpin->setValue(p.maxDurationMs);
    m_jitterXSpin->setValue(p.jitterX);
    m_jitterYSpin->setValue(p.jitterY);
    m_jitterDelaySpin->setValue(p.jitterDelayPct);

    m_stagesGroup->setChecked(p.useStages);
    m_stageTable->setRowCount(0);
    for (int i = 0; i < p.stages.size(); ++i) {
        const SprayStage &st = p.stages.at(i);
        m_stageTable->insertRow(i);
        m_stageTable->setItem(i, 0, new QTableWidgetItem(QString::number(st.durationMs, 'f', 0)));
        m_stageTable->setItem(i, 1, new QTableWidgetItem(QString::number(st.offsetX, 'f', 2)));
        m_stageTable->setItem(i, 2, new QTableWidgetItem(QString::number(st.offsetY, 'f', 2)));
        m_stageTable->setItem(i, 3, new QTableWidgetItem(QString::number(st.delayMs, 'f', 1)));
    }

    if (!m_activeKeymapFile.isEmpty()) {
        const bool linked = (m_store.config().keymapLinks.value(m_activeKeymapFile) == p.name);
        m_linkKeymapCheck->setChecked(linked);
    }

    m_updatingUi = false;
    refreshPredictedCanvas();
}

RecoilPreset RecoilStudioWidget::readPresetFromEditor() const
{
    RecoilPreset p = m_store.getPreset(m_currentPresetName.isEmpty() ? QStringLiteral("default") : m_currentPresetName);
    p.name = m_currentPresetName.isEmpty() ? QStringLiteral("default") : m_currentPresetName;
    p.category = m_presetCategoryBox->currentText().trimmed();
    if (p.category.isEmpty()) p.category = QStringLiteral("General");
    p.description = m_presetDescEdit->text().trimmed();
    p.favorite = m_favoriteBtn->isChecked();
    p.triggerMode = m_triggerModeBox->currentData().toString();
    p.offsetY = m_offsetYSpin->value();
    p.offsetX = m_offsetXSpin->value();
    p.delayMs = qMax(1.0, m_delayMsSpin->value());
    p.delaySec = (std::fabs(p.delayMs - 10.0) < 0.05) ? 0.0 : (p.delayMs / 1000.0);
    p.smoothing = m_smoothingSpin->value();
    p.startDelayMs = m_startDelaySpin->value();
    p.maxDurationMs = m_maxBurstSpin->value();
    p.jitterX = m_jitterXSpin->value();
    p.jitterY = m_jitterYSpin->value();
    p.jitterDelayPct = m_jitterDelaySpin->value();
    p.useStages = m_stagesGroup->isChecked();
    p.stages.clear();

    for (int r = 0; r < m_stageTable->rowCount(); ++r) {
        auto valAt = [&](int col, double fallback) {
            QTableWidgetItem *it = m_stageTable->item(r, col);
            if (!it) return fallback;
            bool ok = false;
            double v = it->text().toDouble(&ok);
            return ok ? v : fallback;
        };
        SprayStage st;
        st.durationMs = qMax(0.0, valAt(0, 400.0));
        st.offsetX = valAt(1, 0.0);
        st.offsetY = valAt(2, 2.0);
        st.delayMs = qMax(1.0, valAt(3, 10.0));
        p.stages.push_back(st);
    }
    return p;
}

void RecoilStudioWidget::onParamEdited()
{
    if (m_updatingUi) return;
    const RecoilPreset p = readPresetFromEditor();
    m_hzBadgeLbl->setText(QStringLiteral("%1 Hz").arg(qRound(p.frequencyHz())));
    pushEditorToEngine();
    refreshPredictedCanvas();
}

void RecoilStudioWidget::onStageTableChanged()
{
    if (m_updatingUi) return;
    pushEditorToEngine();
    refreshPredictedCanvas();
}

void RecoilStudioWidget::pushEditorToEngine()
{
    RecoilEngine::instance().setPreset(readPresetFromEditor());
}

void RecoilStudioWidget::refreshPredictedCanvas()
{
    const RecoilPreset p = readPresetFromEditor();
    const auto pts = simulatePresetTrajectory(p, RecoilEngine::instance().globalSens(),
                                              RecoilEngine::instance().activeScope(), 1500.0);
    if (m_canvas) {
        m_canvas->setPredictedTrajectory(pts);
    }
}

void RecoilStudioWidget::applyStageTemplate(const QString &templateName)
{
    const auto templates = RecoilConfigStore::stageTemplates();
    if (!templates.contains(templateName)) return;
    const auto stages = templates.value(templateName);

    m_updatingUi = true;
    m_stagesGroup->setChecked(true);
    m_stageTable->setRowCount(0);
    for (int i = 0; i < stages.size(); ++i) {
        m_stageTable->insertRow(i);
        m_stageTable->setItem(i, 0, new QTableWidgetItem(QString::number(stages.at(i).durationMs, 'f', 0)));
        m_stageTable->setItem(i, 1, new QTableWidgetItem(QString::number(stages.at(i).offsetX, 'f', 2)));
        m_stageTable->setItem(i, 2, new QTableWidgetItem(QString::number(stages.at(i).offsetY, 'f', 2)));
        m_stageTable->setItem(i, 3, new QTableWidgetItem(QString::number(stages.at(i).delayMs, 'f', 1)));
    }
    m_updatingUi = false;
    onStageTableChanged();
}

void RecoilStudioWidget::syncHotkeysToEngine()
{
    RecoilHotkeys hk;
    hk.enabled = m_hotkeysEnabledCheck->isChecked();
    hk.toggleArm = m_hkArmBox->currentText();
    hk.nextPreset = m_hkNextBox->currentText();
    hk.prevPreset = m_hkPrevBox->currentText();
    hk.cycleScope = m_hkScopeBox->currentText();
    hk.downDec = m_hkDecBox->currentText();
    hk.downInc = m_hkIncBox->currentText();
    RecoilEngine::instance().setHotkeys(hk);
    m_store.config().settings.hotkeys = hk;
    m_store.save();
}

void RecoilStudioWidget::updateArmAndScopeBadges()
{
    auto &eng = RecoilEngine::instance();
    const QString armKey = eng.hotkeys().toggleArm;
    if (eng.isArmed()) {
        m_armBtn->setText(QStringLiteral("■ DISARM (%1)").arg(armKey));
        m_armBtn->setProperty("btnRole", "danger");
    } else {
        m_armBtn->setText(QStringLiteral("⚡ ARM ENGINE (%1)").arg(armKey));
        m_armBtn->setProperty("btnRole", "primary");
    }
    m_armBtn->style()->unpolish(m_armBtn);
    m_armBtn->style()->polish(m_armBtn);

    const QString curScope = eng.activeScope();
    for (auto it = m_scopeBtns.constBegin(); it != m_scopeBtns.constEnd(); ++it) {
        const bool active = (it.key() == curScope);
        it.value()->setProperty("btnRole", active ? "success" : "chip");
        it.value()->style()->unpolish(it.value());
        it.value()->style()->polish(it.value());
    }
}

void RecoilStudioWidget::onTelemetryUpdated(const RecoilTelemetry &snap)
{
    if (m_canvas) {
        m_canvas->setTelemetry(snap);
    }
    if (m_statePill) {
        m_statePill->setText(snap.state);
    }
    if (m_lmbBadge) {
        m_lmbBadge->setText(snap.lmbDown ? QStringLiteral("LMB: DOWN") : QStringLiteral("LMB: OFF"));
    }
    if (m_rmbBadge) {
        m_rmbBadge->setText(snap.rmbDown ? QStringLiteral("RMB: DOWN") : QStringLiteral("RMB: OFF"));
    }
}

void RecoilStudioWidget::selectAdjacentPreset(int delta)
{
    if (m_presetList->count() <= 1) return;
    int row = m_presetList->currentRow();
    if (row < 0) row = 0;
    row = (row + delta + m_presetList->count()) % m_presetList->count();
    m_presetList->setCurrentRow(row);
}

void RecoilStudioWidget::onHotkeyAction(const QString &action, bool shiftHeld)
{
    auto &eng = RecoilEngine::instance();
    if (action == QStringLiteral("toggle_arm")) {
        eng.toggleArmed();
        emit statusLogRequested(eng.isArmed()
            ? QStringLiteral("[Hotkey] No-Recoil ARMED (%1 • %2)").arg(m_currentPresetName, eng.activeScope())
            : QStringLiteral("[Hotkey] No-Recoil STANDBY"));
    } else if (action == QStringLiteral("next_preset")) {
        selectAdjacentPreset(1);
    } else if (action == QStringLiteral("prev_preset")) {
        selectAdjacentPreset(-1);
    } else if (action == QStringLiteral("cycle_scope")) {
        eng.cycleScope();
        m_store.config().settings.activeScope = eng.activeScope();
        m_store.save();
        refreshPredictedCanvas();
        emit statusLogRequested(QStringLiteral("[Hotkey] Scope switched -> %1").arg(eng.activeScope()));
    } else if (action == QStringLiteral("down_dec") || action == QStringLiteral("down_inc")) {
        const double step = shiftHeld ? 0.01 : 0.10;
        const double dir = (action == QStringLiteral("down_inc")) ? 1.0 : -1.0;
        m_offsetYSpin->setValue(qBound(-40.0, m_offsetYSpin->value() + dir * step, 40.0));
        RecoilPreset p = readPresetFromEditor();
        m_store.savePreset(p);
    }
}

void RecoilStudioWidget::onActiveKeymapChanged(const QString &keymapFileName)
{
    m_activeKeymapFile = keymapFileName.trimmed();
    if (m_activeKeymapFile.isEmpty()) return;

    const QString linkedPreset = m_store.config().keymapLinks.value(m_activeKeymapFile);
    m_updatingUi = true;
    m_linkKeymapCheck->setText(QStringLiteral("Auto-Link ke Keymap (%1)").arg(m_activeKeymapFile));
    m_linkKeymapCheck->setChecked(!linkedPreset.isEmpty() && linkedPreset == m_currentPresetName);
    m_updatingUi = false;

    if (!linkedPreset.isEmpty() && linkedPreset != m_currentPresetName
        && m_store.config().presets.contains(linkedPreset)) {
        refreshPresetList(linkedPreset);
        emit statusLogRequested(QStringLiteral("[No-Recoil] Auto-switched preset -> '%1' (linked to %2).")
                                    .arg(linkedPreset, m_activeKeymapFile));
    }
}

} // namespace Recoil
