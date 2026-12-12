#include "recoilstudiowidget.h"
#include "recoilengine.h"
#include "spraycanvaswidget.h"
#include "i18n.h"
#ifdef Q_OS_MACOS
#include "macosrecoilbackend.h"
#endif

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
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QTableWidget>
#include <QTimer>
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
    if (cfg.settings.dryRun) {
        eng.setBackendMode(QStringLiteral("dry_run"));
    } else {
        eng.setBackendMode(cfg.settings.backend);
    }
    eng.setShowMiniHud(cfg.settings.showMiniHud);
    eng.setHotkeys(cfg.settings.hotkeys);
    syncPresetHotkeysToEngine();

    connect(&eng, &RecoilEngine::telemetryUpdated, this, &RecoilStudioWidget::onTelemetryUpdated);
    connect(&eng, &RecoilEngine::hotkeyActionTriggered, this, &RecoilStudioWidget::onHotkeyAction);
    connect(&eng, &RecoilEngine::hudStateChanged, this, &RecoilStudioWidget::updateArmAndScopeBadges);
    connect(&AppI18n::instance(), &AppI18n::languageChanged, this, &RecoilStudioWidget::retranslateUi);

    refreshPresetList(cfg.settings.activePreset);
    updateArmAndScopeBadges();
}

void RecoilStudioWidget::bindI18n(std::function<void()> updater)
{
    if (!updater) return;
    updater();
    m_i18nUpdaters.push_back(std::move(updater));
}

void RecoilStudioWidget::retranslateUi()
{
    for (const auto &fn : m_i18nUpdaters) {
        fn();
    }
    setPoppedOutState(m_isPoppedOut);
    updateArmAndScopeBadges();
    refreshMacPermissionUi();
    if (m_favoriteBtn) {
        m_favoriteBtn->setText(m_favoriteBtn->isChecked()
            ? QStringLiteral("★ Fav")
            : trPlus(QStringLiteral("☆ Favorit"), QStringLiteral("☆ Star")));
    }
    if (m_linkKeymapCheck) {
        if (!m_activeKeymapFile.isEmpty()) {
            m_linkKeymapCheck->setText(trPlus(
                QStringLiteral("Kaitkan Otomatis ke Keymap (%1)"),
                QStringLiteral("Auto-Link to Keymap (%1)")).arg(m_activeKeymapFile));
        } else {
            m_linkKeymapCheck->setText(trPlus(
                QStringLiteral("Kaitkan Otomatis ke Keymap Aktif"),
                QStringLiteral("Auto-Link to Active Keymap")));
        }
    }
}

QString RecoilStudioWidget::activePresetName() const
{
    return m_currentPresetName;
}

void RecoilStudioWidget::setPoppedOutState(bool poppedOut)
{
    m_isPoppedOut = poppedOut;
    if (!m_popOutBtn) return;
    m_popOutBtn->setText(poppedOut
        ? trPlus(QStringLiteral("↙ Kembali ke Tab"), QStringLiteral("↙ Dock to Tab"))
        : QStringLiteral("⧉ Pop-Out"));
}

void RecoilStudioWidget::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(4, 4, 4, 4);
    outer->setSpacing(10);

    // === TOP TACTICAL STATUS BAR (2 compact rows so window fits cleanly on all MacBook screens) ===
    auto *topBar = new QFrame(this);
    topBar->setProperty("card", true);
    auto *topBarVBox = new QVBoxLayout(topBar);
    topBarVBox->setContentsMargins(12, 8, 12, 8);
    topBarVBox->setSpacing(6);

    auto *topRow1 = new QHBoxLayout();
    topRow1->setSpacing(8);

    m_armBtn = new QPushButton(topBar);
    m_armBtn->setProperty("btnRole", "primary");
    m_armBtn->setMinimumWidth(162);
    connect(m_armBtn, &QPushButton::clicked, this, [this]() {
        RecoilEngine::instance().toggleArmed();
        emit statusLogRequested(RecoilEngine::instance().isArmed()
            ? trPlus(QStringLiteral("[Mouse Macro] Macro AKTIF — berjalan sesuai Mode Pemicu yang dipilih."),
                     QStringLiteral("[Mouse Macro] Macro ARMED — active per selected Trigger Mode."))
            : trPlus(QStringLiteral("[Mouse Macro] Macro SIAGA."),
                     QStringLiteral("[Mouse Macro] Macro STANDBY.")));
    });
    topRow1->addWidget(m_armBtn);

    m_statePill = new QLabel(QStringLiteral("STANDBY"), topBar);
    m_statePill->setProperty("role", "badge");
    topRow1->addWidget(m_statePill);

    auto *scopeLbl = new QLabel(QStringLiteral("Scope:"), topBar);
    scopeLbl->setProperty("role", "subtitle");
    topRow1->addWidget(scopeLbl);

    for (const QString &sc : scopeList()) {
        auto *btn = new QPushButton(sc, topBar);
        btn->setProperty("btnRole", "chip");
        btn->setMinimumWidth(38);
        connect(btn, &QPushButton::clicked, this, [this, sc]() {
            RecoilEngine::instance().setActiveScope(sc);
            m_store.config().settings.activeScope = sc;
            m_store.save();
            refreshPredictedCanvas();
            updateArmAndScopeBadges();
        });
        m_scopeBtns.insert(sc, btn);
        topRow1->addWidget(btn);
    }

    auto *sensLbl = new QLabel(QStringLiteral("Sens:"), topBar);
    sensLbl->setProperty("role", "subtitle");
    topRow1->addWidget(sensLbl);

    m_globalSensSpin = new QDoubleSpinBox(topBar);
    m_globalSensSpin->setRange(0.10, 5.00);
    m_globalSensSpin->setSingleStep(0.05);
    m_globalSensSpin->setDecimals(2);
    m_globalSensSpin->setValue(m_store.config().settings.globalSens);
    m_globalSensSpin->setFixedWidth(72);
    connect(m_globalSensSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        RecoilEngine::instance().setGlobalSens(v);
        m_store.config().settings.globalSens = v;
        m_store.save();
        refreshPredictedCanvas();
    });
    topRow1->addWidget(m_globalSensSpin);
    topRow1->addStretch();

    m_popOutBtn = new QPushButton(QStringLiteral("⧉ Pop-Out"), topBar);
    m_popOutBtn->setProperty("btnRole", "chip");
    bindI18n([this]() {
        m_popOutBtn->setToolTip(trPlus(
            QStringLiteral("Lepaskan panel Mouse Macro menjadi jendela mengambang terpisah di samping layar game."),
            QStringLiteral("Detach Mouse Macro panel into a floating window beside the game screen.")));
    });
    connect(m_popOutBtn, &QPushButton::clicked, this, &RecoilStudioWidget::popOutToggleRequested);
    topRow1->addWidget(m_popOutBtn);

    auto *topRow2 = new QHBoxLayout();
    topRow2->setSpacing(8);

    auto *modeLbl = new QLabel(QStringLiteral("Mode:"), topBar);
    modeLbl->setProperty("role", "subtitle");
    topRow2->addWidget(modeLbl);

    m_injectModeBox = new QComboBox(topBar);
    m_injectModeBox->addItem(QString(), QStringLiteral("auto"));
    m_injectModeBox->addItem(QString(), QStringLiteral("direct_touch"));
    m_injectModeBox->addItem(QString(), QStringLiteral("macos_quartz"));
    m_injectModeBox->addItem(QString(), QStringLiteral("dry_run"));
    bindI18n([this]() {
        const QSignalBlocker blocker(m_injectModeBox);
        m_injectModeBox->setItemText(0, trPlus(QStringLiteral("Otomatis Hibrida (Direct Touch + macOS Quartz)"),
                                               QStringLiteral("Auto Hybrid (Direct Touch + macOS Quartz)")));
        m_injectModeBox->setItemText(1, trPlus(QStringLiteral("Hanya Direct Touch (0-Latency Mode ~)"),
                                               QStringLiteral("Direct Touch Only (0-Latency ~ Mode)")));
        m_injectModeBox->setItemText(2, trPlus(QStringLiteral("Kursor macOS Quartz (Desktop & Luar Mode ~)"),
                                               QStringLiteral("macOS Quartz Cursor (Desktop & Outside ~)")));
        m_injectModeBox->setItemText(3, trPlus(QStringLiteral("Simulasi Uji Coba (Dry-Run)"),
                                               QStringLiteral("Dry-Run Simulation")));
    });
    m_injectModeBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_injectModeBox->setMinimumContentsLength(26);
    {
        const QString initMode = m_store.config().settings.dryRun
            ? QStringLiteral("dry_run")
            : m_store.config().settings.backend;
        const int modeIdx = m_injectModeBox->findData(initMode);
        m_injectModeBox->setCurrentIndex(modeIdx >= 0 ? modeIdx : 0);
    }
    connect(m_injectModeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        const QString mode = m_injectModeBox->currentData().toString();
        RecoilEngine::instance().setBackendMode(mode);
        m_store.config().settings.backend = (mode == QStringLiteral("dry_run")) ? QStringLiteral("auto") : mode;
        m_store.config().settings.dryRun = (mode == QStringLiteral("dry_run"));
        m_store.save();
        updateArmAndScopeBadges();
    });
    topRow2->addWidget(m_injectModeBox, 1);

    m_miniHudCheck = new QCheckBox(QStringLiteral("Mini-HUD"), topBar);
    m_miniHudCheck->setChecked(m_store.config().settings.showMiniHud);
    connect(m_miniHudCheck, &QCheckBox::toggled, this, [this](bool on) {
        RecoilEngine::instance().setShowMiniHud(on);
        m_store.config().settings.showMiniHud = on;
        m_store.save();
    });
    topRow2->addWidget(m_miniHudCheck);
#ifdef Q_OS_MACOS
    m_macTestCursorBtn = new QPushButton(topBar);
    m_macTestCursorBtn->setProperty("btnRole", "chip");
    bindI18n([this]() {
        m_macTestCursorBtn->setText(trPlus(QStringLiteral("🎯 Uji Kursor"), QStringLiteral("🎯 Test Cursor")));
        m_macTestCursorBtn->setToolTip(trPlus(
            QStringLiteral("Uji pergerakan kursor macOS nyata (+25px ke bawah) untuk memastikan mode Otomatis Hibrida & macOS Quartz aktif."),
            QStringLiteral("Test real macOS cursor movement (+25px downward) to verify Auto Hybrid & macOS Quartz Cursor mode.")));
    });
    connect(m_macTestCursorBtn, &QPushButton::clicked, this, [this]() {
        const auto res = MacOSRecoilBackend::instance().testCursorMove(25);
        refreshMacPermissionUi();
        emit statusLogRequested(QStringLiteral("[Mouse Macro] %1").arg(res.message));
        if (!res.moved) {
            QMessageBox box(this);
            box.setIcon(QMessageBox::Warning);
            box.setWindowTitle(trPlus(
                QStringLiteral("Izin Accessibility macOS Perlu Di-Refresh"),
                QStringLiteral("macOS Accessibility Permission Needs Refresh")));
            box.setText(trPlus(
                QStringLiteral("Kursor macOS tidak bergerak saat pengujian (+25px).\n\n"
                               "Penyebab umum setelah pembaruan aplikasi (ad-hoc build): macOS masih menyimpan sidik jari build lama.\n\n"
                               "Solusi (5 detik):\n"
                               "1. Buka System Settings → Privacy & Security → Accessibility\n"
                               "2. Pilih 'QtScrcpyPlus', klik tombol minus (-) lalu tambahkan (+) ulang (atau matikan lalu nyalakan lagi)\n"
                               "3. Kembali ke sini dan klik '🎯 Uji Kursor' (tidak perlu restart aplikasi)."),
                QStringLiteral("macOS cursor did not move during the test (+25px).\n\n"
                               "Common cause after an app update (ad-hoc build): macOS still caches the previous build signature.\n\n"
                               "Fix (5 seconds):\n"
                               "1. Open System Settings → Privacy & Security → Accessibility\n"
                               "2. Select 'QtScrcpyPlus', remove (-) and re-add (+) it (or toggle it OFF then ON)\n"
                               "3. Return here and click '🎯 Test Cursor' (no restart needed).")));
            QPushButton *openBtn = box.addButton(
                trPlus(QStringLiteral("Buka Pengaturan Accessibility"), QStringLiteral("Open Accessibility Settings")),
                QMessageBox::AcceptRole);
            box.addButton(trPlus(QStringLiteral("Tutup"), QStringLiteral("Close")), QMessageBox::RejectRole);
            box.exec();
            if (box.clickedButton() == openBtn) {
                MacOSRecoilBackend::instance().requestPermissions();
            }
        }
    });
    topRow2->addWidget(m_macTestCursorBtn);

    m_macPermBtn = new QPushButton(topBar);
    m_macPermBtn->setProperty("btnRole", "chip");
    bindI18n([this]() {
        m_macPermBtn->setToolTip(trPlus(
            QStringLiteral("Direct Touch (mode ~) bekerja tanpa izin tambahan.\n"
                           "Untuk mode Otomatis Hibrida di luar mode ~ dan macOS Quartz Cursor, izinkan QtScrcpyPlus di Privacy & Security → Accessibility."),
            QStringLiteral("Direct Touch (~ mode) works without extra permissions.\n"
                           "For Auto Hybrid outside ~ mode and macOS Quartz Cursor, allow QtScrcpyPlus in Privacy & Security → Accessibility.")));
    });
    connect(m_macPermBtn, &QPushButton::clicked, this, [this]() {
        MacOSRecoilBackend::instance().requestPermissions();
        refreshMacPermissionUi();
        emit statusLogRequested(trPlus(
            QStringLiteral("[Mouse Macro] Membuka Privacy & Security → Accessibility macOS untuk mode Quartz Cursor & Pintasan Global."),
            QStringLiteral("[Mouse Macro] Opening macOS Privacy & Security → Accessibility for Quartz Cursor & Global Hotkeys.")));
    });
    topRow2->addWidget(m_macPermBtn);

    refreshMacPermissionUi();
    m_permRefreshTimer = new QTimer(this);
    m_permRefreshTimer->setInterval(2000);
    connect(m_permRefreshTimer, &QTimer::timeout, this, [this]() {
        if (isVisible()) {
            refreshMacPermissionUi();
        }
    });
    m_permRefreshTimer->start();
#endif

    topBarVBox->addLayout(topRow1);
    topBarVBox->addLayout(topRow2);
    outer->addWidget(topBar);

    // === MAIN 3-COLUMN STUDIO BODY ===
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    // --- COLUMN 1: PRESET ARMORY ---
    auto *armoryBox = new QGroupBox(splitter);
    auto *armoryLayout = new QVBoxLayout(armoryBox);
    armoryLayout->setSpacing(8);

    auto *filterRow = new QHBoxLayout();
    m_searchEdit = new QLineEdit(armoryBox);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { refreshPresetList(m_currentPresetName); });
    m_categoryFilterBox = new QComboBox(armoryBox);
    const QStringList catKeys = {QStringLiteral("All"), QStringLiteral("Favorites"),
                                 QStringLiteral("AR"), QStringLiteral("SMG"), QStringLiteral("LMG"),
                                 QStringLiteral("DMR"), QStringLiteral("Mobile"), QStringLiteral("General")};
    for (const QString &ck : catKeys) {
        m_categoryFilterBox->addItem(ck, ck);
    }
    m_categoryFilterBox->setFixedWidth(96);
    connect(m_categoryFilterBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        refreshPresetList(m_currentPresetName);
    });
    filterRow->addWidget(m_searchEdit, 1);
    filterRow->addWidget(m_categoryFilterBox);
    armoryLayout->addLayout(filterRow);

    m_presetList = new QListWidget(armoryBox);
    m_presetList->setMinimumWidth(205);
    connect(m_presetList, &QListWidget::currentItemChanged, this, &RecoilStudioWidget::onPresetListSelectionChanged);
    armoryLayout->addWidget(m_presetList, 1);

    m_linkKeymapCheck = new QCheckBox(armoryBox);
    connect(m_linkKeymapCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_updatingUi || m_activeKeymapFile.isEmpty() || m_currentPresetName.isEmpty()) return;
        if (checked) {
            m_store.config().keymapLinks.insert(m_activeKeymapFile, m_currentPresetName);
            emit statusLogRequested(trPlus(
                QStringLiteral("[Mouse Macro] Keymap '%1' dikaitkan ke preset '%2'."),
                QStringLiteral("[Mouse Macro] Linked keymap '%1' to preset '%2'."))
                                        .arg(m_activeKeymapFile, m_currentPresetName));
        } else {
            m_store.config().keymapLinks.remove(m_activeKeymapFile);
        }
        m_store.save();
    });
    armoryLayout->addWidget(m_linkKeymapCheck);

    auto *crudGrid = new QGridLayout();
    crudGrid->setSpacing(6);
    auto *saveBtn = new QPushButton(armoryBox);
    saveBtn->setProperty("btnRole", "success");
    connect(saveBtn, &QPushButton::clicked, this, [this]() {
        RecoilPreset p = readPresetFromEditor();
        m_store.savePreset(p);
        m_store.config().settings.activePreset = p.name;
        m_store.save();
        syncPresetHotkeysToEngine();
        refreshPresetList(p.name);
        emit statusLogRequested(trPlus(
            QStringLiteral("[Mouse Macro] Preset '%1' disimpan ke settings.json."),
            QStringLiteral("[Mouse Macro] Saved preset '%1' to settings.json.")).arg(p.name));
    });

    auto *newBtn = new QPushButton(armoryBox);
    connect(newBtn, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(
            this,
            trPlus(QStringLiteral("Preset Baru"), QStringLiteral("New Preset")),
            trPlus(QStringLiteral("Nama preset senjata:"), QStringLiteral("Weapon preset name:")),
            QLineEdit::Normal, QStringLiteral("Custom AR"), &ok).trimmed();
        if (!ok || name.isEmpty()) return;
        RecoilPreset p = readPresetFromEditor();
        p.name = name;
        m_store.savePreset(p);
        m_store.config().settings.activePreset = name;
        m_store.save();
        refreshPresetList(name);
    });

    auto *dupBtn = new QPushButton(armoryBox);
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

    auto *delBtn = new QPushButton(armoryBox);
    delBtn->setProperty("btnRole", "danger");
    connect(delBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentPresetName == QStringLiteral("default")) {
            QMessageBox::information(this, QStringLiteral("Info"),
                trPlus(QStringLiteral("Preset 'default' tidak dapat dihapus."),
                       QStringLiteral("The 'default' preset cannot be deleted.")));
            return;
        }
        if (m_store.deletePreset(m_currentPresetName)) {
            syncPresetHotkeysToEngine();
            refreshPresetList(QStringLiteral("default"));
        }
    });

    auto *importBtn = new QPushButton(armoryBox);
    connect(importBtn, &QPushButton::clicked, this, [this]() {
        const QString fp = QFileDialog::getOpenFileName(
            this,
            trPlus(QStringLiteral("Impor Preset JSON"), QStringLiteral("Import Preset JSON")),
            QString(), QStringLiteral("JSON (*.json)"));
        if (fp.isEmpty()) return;
        QString imported;
        if (m_store.importPresetFromFile(fp, imported)) {
            refreshPresetList(imported);
            emit statusLogRequested(trPlus(
                QStringLiteral("[Mouse Macro] Preset '%1' berhasil diimpor."),
                QStringLiteral("[Mouse Macro] Imported preset '%1'.")).arg(imported));
        }
    });

    auto *exportBtn = new QPushButton(armoryBox);
    connect(exportBtn, &QPushButton::clicked, this, [this]() {
        const RecoilPreset p = readPresetFromEditor();
        const QString fp = QFileDialog::getSaveFileName(
            this,
            trPlus(QStringLiteral("Ekspor Preset JSON"), QStringLiteral("Export Preset JSON")),
            p.name + QStringLiteral(".json"), QStringLiteral("JSON (*.json)"));
        if (!fp.isEmpty() && m_store.exportPresetToFile(p, fp)) {
            emit statusLogRequested(trPlus(
                QStringLiteral("[Mouse Macro] Preset '%1' berhasil diekspor."),
                QStringLiteral("[Mouse Macro] Exported '%1'.")).arg(p.name));
        }
    });

    bindI18n([=]() {
        armoryBox->setTitle(trPlus(QStringLiteral("Gudang Preset (Mouse Macro)"), QStringLiteral("Preset Armory (Mouse Macro)")));
        m_searchEdit->setPlaceholderText(trPlus(QStringLiteral("Cari senjata / preset..."), QStringLiteral("Search weapon / preset...")));
        {
            const QSignalBlocker blocker(m_categoryFilterBox);
            m_categoryFilterBox->setItemText(0, trPlus(QStringLiteral("Semua"), QStringLiteral("All")));
            m_categoryFilterBox->setItemText(1, trPlus(QStringLiteral("Favorit"), QStringLiteral("Favorites")));
            m_categoryFilterBox->setItemText(7, trPlus(QStringLiteral("Umum"), QStringLiteral("General")));
        }
        m_linkKeymapCheck->setToolTip(trPlus(
            QStringLiteral("Saat profil keymap dipilih di tab Keymap, preset Mouse Macro ini otomatis ikut aktif."),
            QStringLiteral("Automatically activates this Mouse Macro preset whenever the linked keymap profile is selected.")));
        saveBtn->setText(trPlus(QStringLiteral("Simpan"), QStringLiteral("Save")));
        newBtn->setText(trPlus(QStringLiteral("+ Baru"), QStringLiteral("+ New")));
        dupBtn->setText(trPlus(QStringLiteral("Duplikat"), QStringLiteral("Duplicate")));
        delBtn->setText(trPlus(QStringLiteral("Hapus"), QStringLiteral("Delete")));
        importBtn->setText(trPlus(QStringLiteral("Impor"), QStringLiteral("Import")));
        exportBtn->setText(trPlus(QStringLiteral("Ekspor"), QStringLiteral("Export")));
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
    auto *tuneBox = new QGroupBox(centerHost);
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
    m_favoriteBtn = new QPushButton(tuneBox);
    m_favoriteBtn->setCheckable(true);
    m_favoriteBtn->setFixedWidth(82);
    connect(m_favoriteBtn, &QPushButton::toggled, this, [this](bool fav) {
        m_favoriteBtn->setText(fav ? QStringLiteral("★ Fav")
                                   : trPlus(QStringLiteral("☆ Favorit"), QStringLiteral("☆ Star")));
        onParamEdited();
    });
    metaRow->addWidget(m_presetCategoryBox);
    metaRow->addWidget(m_presetDescEdit, 1);
    metaRow->addWidget(m_favoriteBtn);
    tuneGrid->addLayout(metaRow, 0, 0, 1, 4);

    m_triggerModeBox = new QComboBox(tuneBox);
    m_triggerModeBox->addItem(QString(), QStringLiteral("lmb_ads"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("lmb_ads_smart"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("lmb"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("rmb"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("mmb"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("mb4"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("mb5"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("custom"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("ads_custom"));
    m_triggerModeBox->addItem(QString(), QStringLiteral("always"));

    m_customTriggerBtn = new UniversalInput::KeyCaptureButton(UniversalInput::KeyCaptureButton::HotkeyTokenMode, false, tuneBox);
    m_customTriggerBtn->setValue(QStringLiteral("MB4"));
    m_customTriggerBtn->setMinimumWidth(88);
    m_customTriggerBtn->setVisible(false);
    connect(m_customTriggerBtn, &UniversalInput::KeyCaptureButton::valueChanged, this, &RecoilStudioWidget::onParamEdited);

    m_presetHotkeyBtn = new UniversalInput::KeyCaptureButton(UniversalInput::KeyCaptureButton::HotkeyTokenMode, false, tuneBox);
    m_presetHotkeyBtn->setValue(QStringLiteral("NONE"));
    m_presetHotkeyBtn->setMinimumWidth(84);
    connect(m_presetHotkeyBtn, &UniversalInput::KeyCaptureButton::valueChanged, this, [this]() {
        const QString v = m_presetHotkeyBtn->value();
        if (v.compare(QStringLiteral("LMB"), Qt::CaseInsensitive) == 0
            || v.compare(QStringLiteral("RMB"), Qt::CaseInsensitive) == 0) {
            m_presetHotkeyBtn->setValue(QStringLiteral("NONE"));
            emit statusLogRequested(trPlus(
                QStringLiteral("[Mouse Macro] LMB & RMB dicadangkan untuk Tembak/ADS — gunakan tombol lain (mis. F2–F6, MB4, MB5, 1–5) untuk Pintasan Preset."),
                QStringLiteral("[Mouse Macro] LMB & RMB are reserved for Fire/ADS — use another key (e.g. F2–F6, MB4, MB5, 1–5) for Preset Switch Hotkey.")));
        }
        onParamEdited();
        syncPresetHotkeysToEngine();
    });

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

    auto *trigLbl = new QLabel(tuneBox);
    auto *pullYLbl = new QLabel(tuneBox);
    auto *pullXLbl = new QLabel(tuneBox);
    auto *tickLbl = new QLabel(tuneBox);
    auto *smoothLbl = new QLabel(tuneBox);
    auto *startDelayLbl = new QLabel(tuneBox);
    auto *maxBurstLbl = new QLabel(tuneBox);
    auto *jitXyLbl = new QLabel(tuneBox);
    auto *jitTimeLbl = new QLabel(tuneBox);
    auto *presetHkLbl = new QLabel(tuneBox);
    auto *presetHkHint = new QLabel(tuneBox);
    presetHkHint->setProperty("role", "hint");
    presetHkHint->setWordWrap(true);

    tuneGrid->addWidget(trigLbl, 1, 0);
    auto *trigRow = new QHBoxLayout();
    trigRow->setSpacing(6);
    trigRow->addWidget(m_triggerModeBox, 1);
    trigRow->addWidget(m_customTriggerBtn);
    tuneGrid->addLayout(trigRow, 1, 1, 1, 2);
    tuneGrid->addWidget(m_hzBadgeLbl, 1, 3);

    tuneGrid->addWidget(pullYLbl, 2, 0);
    tuneGrid->addWidget(m_offsetYSpin, 2, 1);
    tuneGrid->addWidget(pullXLbl, 2, 2);
    tuneGrid->addWidget(m_offsetXSpin, 2, 3);

    tuneGrid->addWidget(tickLbl, 3, 0);
    tuneGrid->addWidget(m_delayMsSpin, 3, 1);
    tuneGrid->addWidget(smoothLbl, 3, 2);
    tuneGrid->addWidget(m_smoothingSpin, 3, 3);

    tuneGrid->addWidget(startDelayLbl, 4, 0);
    tuneGrid->addWidget(m_startDelaySpin, 4, 1);
    tuneGrid->addWidget(maxBurstLbl, 4, 2);
    tuneGrid->addWidget(m_maxBurstSpin, 4, 3);

    tuneGrid->addWidget(jitXyLbl, 5, 0);
    auto *jitRow = new QHBoxLayout();
    jitRow->addWidget(m_jitterXSpin);
    jitRow->addWidget(m_jitterYSpin);
    tuneGrid->addLayout(jitRow, 5, 1);
    tuneGrid->addWidget(jitTimeLbl, 5, 2);
    tuneGrid->addWidget(m_jitterDelaySpin, 5, 3);

    tuneGrid->addWidget(presetHkLbl, 6, 0);
    tuneGrid->addWidget(m_presetHotkeyBtn, 6, 1);
    tuneGrid->addWidget(presetHkHint, 6, 2, 1, 2);

    bindI18n([=]() {
        tuneBox->setTitle(trPlus(QStringLiteral("Pengaturan Presisi Macro"), QStringLiteral("Precision Macro Tuning")));
        m_presetDescEdit->setPlaceholderText(trPlus(QStringLiteral("Deskripsi senjata / attachment..."), QStringLiteral("Weapon / attachment notes...")));
        {
            const QSignalBlocker blocker(m_triggerModeBox);
            m_triggerModeBox->setItemText(0, trPlus(QStringLiteral("Tahan RMB + LMB (ADS + Tembak — Bawaan)"), QStringLiteral("Hold RMB + LMB (ADS + Fire — Default)")));
            m_triggerModeBox->setItemText(1, trPlus(QStringLiteral("ADS Cerdas + Tembak (Ketuk/Tahan RMB + LMB)"), QStringLiteral("Smart ADS + Fire (Tap/Hold RMB + LMB)")));
            m_triggerModeBox->setItemText(2, trPlus(QStringLiteral("Hanya Tembak / Klik Kiri (LMB)"), QStringLiteral("Fire / Left Click Only (LMB)")));
            m_triggerModeBox->setItemText(3, trPlus(QStringLiteral("Hanya Klik Kanan (RMB)"), QStringLiteral("Right Click Only (RMB)")));
            m_triggerModeBox->setItemText(4, trPlus(QStringLiteral("Klik Tengah (MMB)"), QStringLiteral("Middle Click (MMB)")));
            m_triggerModeBox->setItemText(5, trPlus(QStringLiteral("Tombol Samping 4 (MB4)"), QStringLiteral("Side Button 4 (MB4)")));
            m_triggerModeBox->setItemText(6, trPlus(QStringLiteral("Tombol Samping 5 (MB5)"), QStringLiteral("Side Button 5 (MB5)")));
            m_triggerModeBox->setItemText(7, trPlus(QStringLiteral("Tombol Kustom Keyboard / Mouse"), QStringLiteral("Custom Key / Mouse Button")));
            m_triggerModeBox->setItemText(8, trPlus(QStringLiteral("ADS (RMB) + Tombol Kustom"), QStringLiteral("ADS (RMB) + Custom Key/Mouse")));
            m_triggerModeBox->setItemText(9, trPlus(QStringLiteral("Selalu Aktif (Uji)"), QStringLiteral("Always Active (Test)")));
        }
        trigLbl->setText(trPlus(QStringLiteral("Mode Pemicu:"), QStringLiteral("Trigger Mode:")));
        pullYLbl->setText(trPlus(QStringLiteral("Tarikan Vertikal (Y):"), QStringLiteral("Vertical Pull (Y):")));
        pullXLbl->setText(QStringLiteral("Horizontal (X):"));
        tickLbl->setText(trPlus(QStringLiteral("Jeda Tick (ms):"), QStringLiteral("Tick Delay (ms):")));
        smoothLbl->setText(trPlus(QStringLiteral("Penghalusan (1–8x):"), QStringLiteral("Smoothing (1–8x):")));
        startDelayLbl->setText(trPlus(QStringLiteral("Jeda Awal (ms):"), QStringLiteral("Start Delay (ms):")));
        maxBurstLbl->setText(trPlus(QStringLiteral("Durasi Maks (ms):"), QStringLiteral("Max Burst (ms):")));
        jitXyLbl->setText(trPlus(QStringLiteral("Variasi Acak X/Y:"), QStringLiteral("Humanize Jitter X/Y:")));
        jitTimeLbl->setText(trPlus(QStringLiteral("Variasi Waktu %:"), QStringLiteral("Jitter Timing %:")));
        presetHkLbl->setText(trPlus(QStringLiteral("Pintasan Ganti Preset:"), QStringLiteral("Preset Switch Hotkey:")));
        presetHkHint->setText(trPlus(
            QStringLiteral("Klik lalu tekan tombol keyboard / mouse apa saja untuk langsung beralih ke senjata ini."),
            QStringLiteral("Click then press any keyboard / mouse button to jump straight to this weapon.")));
    });

    for (QDoubleSpinBox *sp : {m_offsetYSpin, m_offsetXSpin, m_delayMsSpin, m_startDelaySpin,
                               m_maxBurstSpin, m_jitterXSpin, m_jitterYSpin, m_jitterDelaySpin}) {
        connect(sp, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &RecoilStudioWidget::onParamEdited);
    }
    connect(m_smoothingSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &RecoilStudioWidget::onParamEdited);
    connect(m_triggerModeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
        updateCustomTriggerVisibility();
        onParamEdited();
    });
    connect(m_presetCategoryBox, &QComboBox::currentTextChanged, this, &RecoilStudioWidget::onParamEdited);
    connect(m_presetDescEdit, &QLineEdit::editingFinished, this, &RecoilStudioWidget::onParamEdited);

    centerLayout->addWidget(tuneBox);

    // Multi-Stage Macro Curve Editor
    m_stagesGroup = new QGroupBox(centerHost);
    m_stagesGroup->setCheckable(true);
    m_stagesGroup->setChecked(false);
    connect(m_stagesGroup, &QGroupBox::toggled, this, &RecoilStudioWidget::onParamEdited);
    auto *stLayout = new QVBoxLayout(m_stagesGroup);
    stLayout->setSpacing(8);

    auto *tplRow = new QHBoxLayout();
    m_templateBox = new QComboBox(m_stagesGroup);
    const auto templates = RecoilConfigStore::stageTemplates();
    for (auto it = templates.constBegin(); it != templates.constEnd(); ++it) {
        m_templateBox->addItem(it.key(), it.key());
    }
    auto *applyTplBtn = new QPushButton(m_stagesGroup);
    connect(applyTplBtn, &QPushButton::clicked, this, [this]() {
        applyStageTemplate(m_templateBox->currentData().toString());
    });
    auto *addStageBtn = new QPushButton(m_stagesGroup);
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
    auto *remStageBtn = new QPushButton(m_stagesGroup);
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
    m_stageTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_stageTable->setMinimumHeight(110);
    m_stageTable->setMaximumHeight(165);
    connect(m_stageTable, &QTableWidget::cellChanged, this, &RecoilStudioWidget::onStageTableChanged);
    stLayout->addWidget(m_stageTable);
    centerLayout->addWidget(m_stagesGroup);

    bindI18n([=]() {
        m_stagesGroup->setTitle(trPlus(QStringLiteral("Editor Kurva Macro Multi-Tahap"), QStringLiteral("Multi-Stage Macro Curve Editor")));
        {
            const QSignalBlocker blocker(m_templateBox);
            for (int i = 0; i < m_templateBox->count(); ++i) {
                const QString k = m_templateBox->itemData(i).toString();
                if (k == QStringLiteral("Linear Pull")) {
                    m_templateBox->setItemText(i, trPlus(QStringLiteral("Tarikan Lurus (Linear)"), k));
                } else if (k == QStringLiteral("Vertical Ramp (AR)")) {
                    m_templateBox->setItemText(i, trPlus(QStringLiteral("Tanjakan Vertikal (AR)"), k));
                } else if (k == QStringLiteral("Heavy AK 7-Shape")) {
                    m_templateBox->setItemText(i, trPlus(QStringLiteral("AK Berat Pola-7"), k));
                } else if (k == QStringLiteral("Sustained LMG")) {
                    m_templateBox->setItemText(i, trPlus(QStringLiteral("LMG Tembakan Panjang"), k));
                }
            }
        }
        applyTplBtn->setText(trPlus(QStringLiteral("Terapkan Template"), QStringLiteral("Apply Template")));
        addStageBtn->setText(trPlus(QStringLiteral("+ Tahap"), QStringLiteral("+ Stage")));
        remStageBtn->setText(trPlus(QStringLiteral("- Tahap"), QStringLiteral("- Stage")));
        m_stageTable->setHorizontalHeaderLabels({
            trPlus(QStringLiteral("Durasi (ms)"), QStringLiteral("Duration (ms)")),
            QStringLiteral("Offset X"),
            QStringLiteral("Offset Y"),
            trPlus(QStringLiteral("Jeda (ms)"), QStringLiteral("Delay (ms)"))
        });
    });

    // Hotkey Bindings (Universal All-Keys & Mouse Button Recorder)
    auto *hkBox = new QGroupBox(centerHost);
    auto *hkGrid = new QGridLayout(hkBox);
    hkGrid->setSpacing(6);

    m_hotkeysEnabledCheck = new QCheckBox(hkBox);
    m_hotkeysEnabledCheck->setChecked(m_store.config().settings.hotkeys.enabled);
    connect(m_hotkeysEnabledCheck, &QCheckBox::toggled, this, &RecoilStudioWidget::syncHotkeysToEngine);
    hkGrid->addWidget(m_hotkeysEnabledCheck, 0, 0, 1, 4);

    auto makeHkBtn = [&](const QString &curVal) {
        auto *btn = new UniversalInput::KeyCaptureButton(UniversalInput::KeyCaptureButton::HotkeyTokenMode, false, hkBox);
        btn->setValue(curVal);
        connect(btn, &UniversalInput::KeyCaptureButton::valueChanged, this, &RecoilStudioWidget::syncHotkeysToEngine);
        return btn;
    };

    const auto &hk = m_store.config().settings.hotkeys;
    m_hkArmBtn = makeHkBtn(hk.toggleArm);
    m_hkScopeBtn = makeHkBtn(hk.cycleScope);
    m_hkPrevBtn = makeHkBtn(hk.prevPreset);
    m_hkNextBtn = makeHkBtn(hk.nextPreset);
    m_hkDecBtn = makeHkBtn(hk.downDec);
    m_hkIncBtn = makeHkBtn(hk.downInc);

    auto *hkArmLbl = new QLabel(hkBox);
    auto *hkScopeLbl = new QLabel(hkBox);
    auto *hkPrevLbl = new QLabel(hkBox);
    auto *hkNextLbl = new QLabel(hkBox);
    auto *hkDecLbl = new QLabel(hkBox);
    auto *hkIncLbl = new QLabel(hkBox);

    hkGrid->addWidget(hkArmLbl, 1, 0);
    hkGrid->addWidget(m_hkArmBtn, 1, 1);
    hkGrid->addWidget(hkScopeLbl, 1, 2);
    hkGrid->addWidget(m_hkScopeBtn, 1, 3);

    hkGrid->addWidget(hkPrevLbl, 2, 0);
    hkGrid->addWidget(m_hkPrevBtn, 2, 1);
    hkGrid->addWidget(hkNextLbl, 2, 2);
    hkGrid->addWidget(m_hkNextBtn, 2, 3);

    hkGrid->addWidget(hkDecLbl, 3, 0);
    hkGrid->addWidget(m_hkDecBtn, 3, 1);
    hkGrid->addWidget(hkIncLbl, 3, 2);
    hkGrid->addWidget(m_hkIncBtn, 3, 3);

    auto *hkTip = new QLabel(hkBox);
    hkTip->setProperty("role", "hint");
    hkTip->setWordWrap(true);
    hkGrid->addWidget(hkTip, 4, 0, 1, 4);

    bindI18n([=]() {
        hkBox->setTitle(trPlus(
            QStringLiteral("Pintasan Global & In-Game (Klik Kotak → Tekan Tombol Apa Saja)"),
            QStringLiteral("Global & In-Game Hotkeys (Click Box → Press Any Key / Mouse)")));
        m_hotkeysEnabledCheck->setText(trPlus(
            QStringLiteral("Aktifkan Pintasan Global (Mendukung Semua Tombol Keyboard & Mouse MB1–MB27)"),
            QStringLiteral("Enable Global Hotkeys (Supports All Keyboard & Mouse Buttons MB1–MB27)")));
        hkArmLbl->setText(trPlus(QStringLiteral("Aktif/Nonaktif:"), QStringLiteral("Arm/Disarm:")));
        hkScopeLbl->setText(trPlus(QStringLiteral("Ganti Scope:"), QStringLiteral("Cycle Scope:")));
        hkPrevLbl->setText(trPlus(QStringLiteral("Preset Sebelumnya:"), QStringLiteral("Prev Preset:")));
        hkNextLbl->setText(trPlus(QStringLiteral("Preset Berikutnya:"), QStringLiteral("Next Preset:")));
        hkDecLbl->setText(trPlus(QStringLiteral("Tarikan Y - :"), QStringLiteral("Pull Y - :")));
        hkIncLbl->setText(trPlus(QStringLiteral("Tarikan Y + :"), QStringLiteral("Pull Y + :")));
        hkTip->setText(trPlus(
            QStringLiteral("Tip: Klik kotak tombol → tekan tombol keyboard/mouse apa pun (Esc = batal, Backspace = NONE)."),
            QStringLiteral("Tip: Click a key box → press any keyboard/mouse button (Esc = cancel, Backspace = NONE).")));
    });

    centerLayout->addWidget(hkBox);
    centerLayout->addStretch();
    centerScroll->setWidget(centerHost);

    // --- COLUMN 3: 2D SPRAY VISUALIZER & INTERACTIVE TEST PAD ---
    auto *vizBox = new QGroupBox(splitter);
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
    m_testFireBtn = new QPushButton(vizBox);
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

    bindI18n([=]() {
        vizBox->setTitle(trPlus(QStringLiteral("Visualisasi Langsung && Area Uji"), QStringLiteral("Live Visualizer && Test Pad")));
        m_testFireBtn->setText(trPlus(QStringLiteral("🎯 Tahan untuk Simulasi Tembak"), QStringLiteral("🎯 Hold to Simulate Fire")));
    });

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
    const QString catKey = m_categoryFilterBox
        ? m_categoryFilterBox->currentData().toString()
        : QStringLiteral("All");
    const QStringList names = m_store.orderedPresetNames(
        m_searchEdit ? m_searchEdit->text() : QString(),
        catKey.isEmpty() ? QStringLiteral("All") : catKey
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
    m_favoriteBtn->setText(p.favorite
        ? QStringLiteral("★ Fav")
        : trPlus(QStringLiteral("☆ Favorit"), QStringLiteral("☆ Star")));

    if (p.triggerMode.startsWith(QStringLiteral("custom:"))) {
        const int idx = m_triggerModeBox->findData(QStringLiteral("custom"));
        m_triggerModeBox->setCurrentIndex(idx >= 0 ? idx : 0);
        m_customTriggerBtn->setValue(p.triggerMode.mid(7));
    } else if (p.triggerMode.startsWith(QStringLiteral("ads_custom:"))) {
        const int idx = m_triggerModeBox->findData(QStringLiteral("ads_custom"));
        m_triggerModeBox->setCurrentIndex(idx >= 0 ? idx : 0);
        m_customTriggerBtn->setValue(p.triggerMode.mid(11));
    } else {
        const int trigIdx = m_triggerModeBox->findData(p.triggerMode);
        m_triggerModeBox->setCurrentIndex(trigIdx >= 0 ? trigIdx : 0);
    }
    updateCustomTriggerVisibility();
    m_presetHotkeyBtn->setValue(p.hotkey.isEmpty() ? QStringLiteral("NONE") : p.hotkey);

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
    const QString rawTrig = m_triggerModeBox->currentData().toString();
    if (rawTrig == QStringLiteral("custom")) {
        const QString tok = m_customTriggerBtn ? m_customTriggerBtn->value() : QStringLiteral("MB4");
        p.triggerMode = QStringLiteral("custom:") + (tok.isEmpty() ? QStringLiteral("MB4") : tok);
    } else if (rawTrig == QStringLiteral("ads_custom")) {
        const QString tok = m_customTriggerBtn ? m_customTriggerBtn->value() : QStringLiteral("MB4");
        p.triggerMode = QStringLiteral("ads_custom:") + (tok.isEmpty() ? QStringLiteral("MB4") : tok);
    } else {
        p.triggerMode = rawTrig;
    }
    if (m_presetHotkeyBtn) {
        const QString hk = m_presetHotkeyBtn->value();
        p.hotkey = (hk.compare(QStringLiteral("NONE"), Qt::CaseInsensitive) == 0) ? QString() : hk;
    }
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
    m_store.savePreset(p);
    pushEditorToEngine();
    refreshPredictedCanvas();
}

void RecoilStudioWidget::onStageTableChanged()
{
    if (m_updatingUi) return;
    const RecoilPreset p = readPresetFromEditor();
    m_store.savePreset(p);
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

void RecoilStudioWidget::updateCustomTriggerVisibility()
{
    if (!m_triggerModeBox || !m_customTriggerBtn) return;
    const QString mode = m_triggerModeBox->currentData().toString();
    m_customTriggerBtn->setVisible(mode == QStringLiteral("custom") || mode == QStringLiteral("ads_custom"));
}

void RecoilStudioWidget::syncPresetHotkeysToEngine()
{
    QMap<QString, QString> map;
    const auto &presets = m_store.config().presets;
    for (auto it = presets.constBegin(); it != presets.constEnd(); ++it) {
        if (!it.value().hotkey.isEmpty() && it.value().hotkey.compare(QStringLiteral("NONE"), Qt::CaseInsensitive) != 0) {
            map.insert(it.key(), it.value().hotkey);
        }
    }
    RecoilEngine::instance().setPresetHotkeys(map);
}

void RecoilStudioWidget::syncHotkeysToEngine()
{
    RecoilHotkeys hk;
    hk.enabled = m_hotkeysEnabledCheck->isChecked();
    hk.toggleArm = m_hkArmBtn->value();
    hk.nextPreset = m_hkNextBtn->value();
    hk.prevPreset = m_hkPrevBtn->value();
    hk.cycleScope = m_hkScopeBtn->value();
    hk.downDec = m_hkDecBtn->value();
    hk.downInc = m_hkIncBtn->value();
    RecoilEngine::instance().setHotkeys(hk);
    m_store.config().settings.hotkeys = hk;
    m_store.save();
    updateArmAndScopeBadges();
}

void RecoilStudioWidget::refreshMacPermissionUi()
{
#ifdef Q_OS_MACOS
    if (!m_macPermBtn) return;
    auto &mac = MacOSRecoilBackend::instance();
    const bool trusted = mac.isAccessibilityTrusted();
    if (trusted && !mac.isEventTapActive()) {
        mac.ensureEventTap();
    }
    const bool tapOk = mac.isEventTapActive();
    m_macPermBtn->setText(trusted
        ? (tapOk ? QStringLiteral("✓ Quartz Fusion") : QStringLiteral("✓ Quartz OK"))
        : trPlus(QStringLiteral("🔓 Izin macOS"), QStringLiteral("🔓 macOS Permission")));
    m_macPermBtn->setProperty("btnRole", trusted ? "success" : "chip");
    m_macPermBtn->style()->unpolish(m_macPermBtn);
    m_macPermBtn->style()->polish(m_macPermBtn);
#endif
}

void RecoilStudioWidget::updateArmAndScopeBadges()
{
    auto &eng = RecoilEngine::instance();
    const QString armKey = eng.hotkeys().toggleArm;
    if (eng.isArmed()) {
        m_armBtn->setText(trPlus(QStringLiteral("■ NONAKTIFKAN (%1)"), QStringLiteral("■ DISARM (%1)")).arg(armKey));
        m_armBtn->setProperty("btnRole", "danger");
    } else {
        m_armBtn->setText(trPlus(QStringLiteral("⚡ AKTIFKAN MACRO (%1)"), QStringLiteral("⚡ ARM MACRO (%1)")).arg(armKey));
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
            ? QStringLiteral("[Hotkey] Mouse Macro ARMED (%1 • %2)").arg(m_currentPresetName, eng.activeScope())
            : QStringLiteral("[Hotkey] Mouse Macro STANDBY"));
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
    } else if (action.startsWith(QStringLiteral("preset:"))) {
        const QString targetPreset = action.mid(7);
        if (!targetPreset.isEmpty() && m_store.config().presets.contains(targetPreset)) {
            refreshPresetList(targetPreset);
            emit statusLogRequested(QStringLiteral("[Hotkey] Direct Weapon Preset -> '%1'").arg(targetPreset));
        }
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
    m_linkKeymapCheck->setText(trPlus(
        QStringLiteral("Kaitkan Otomatis ke Keymap (%1)"),
        QStringLiteral("Auto-Link to Keymap (%1)")).arg(m_activeKeymapFile));
    m_linkKeymapCheck->setChecked(!linkedPreset.isEmpty() && linkedPreset == m_currentPresetName);
    m_updatingUi = false;

    if (!linkedPreset.isEmpty() && linkedPreset != m_currentPresetName
        && m_store.config().presets.contains(linkedPreset)) {
        refreshPresetList(linkedPreset);
        emit statusLogRequested(trPlus(
            QStringLiteral("[Mouse Macro] Preset otomatis beralih -> '%1' (terkait ke %2)."),
            QStringLiteral("[Mouse Macro] Auto-switched preset -> '%1' (linked to %2)."))
                                    .arg(linkedPreset, m_activeKeymapFile));
    }
}

} // namespace Recoil
