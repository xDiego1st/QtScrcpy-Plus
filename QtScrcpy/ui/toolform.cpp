#include <QDebug>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHideEvent>
#include <QLabel>
#include <QLayoutItem>
#include <QMouseEvent>
#include <QMoveEvent>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShowEvent>
#include <QStyle>
#include <QVBoxLayout>

#include "i18n.h"
#include "iconhelper.h"
#include "toolform.h"
#include "ui_toolform.h"
#include "videoform.h"
#include "../groupcontroller/groupcontroller.h"
#include "../recoil/recoilengine.h"

namespace {
QString makeToolTip(const QString &title, const QString &desc)
{
    return QStringLiteral("<b>%1</b><br><span style='font-size:11px;'>%2</span>").arg(title, desc);
}
} // namespace

ToolForm::ToolForm(QWidget *adsorbWidget, AdsorbPositions adsorbPos)
    : MagneticWidget(adsorbWidget, adsorbPos)
    , ui(new Ui::ToolForm)
    , m_streamWidget(adsorbWidget)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setFocusPolicy(Qt::NoFocus);

    buildResponsiveLayout();
    initStyle();
    applyTooltips();
    connect(&AppI18n::instance(), &AppI18n::languageChanged, this, &ToolForm::applyTooltips);
    updateGroupControl();
    updateCameraMode();
    syncWithStream();
}

ToolForm::~ToolForm()
{
    delete ui;
}

void ToolForm::setSerial(const QString &serial)
{
    m_serial = serial;
    updateCameraMode();
    syncWithStream();
}

bool ToolForm::isHost()
{
    return m_isHost;
}

void ToolForm::buildResponsiveLayout()
{
    m_nrtuiBtn = new QPushButton(this);
    m_nrtuiBtn->setObjectName(QStringLiteral("nrtuiBtn"));
    connect(m_nrtuiBtn, &QPushButton::clicked, this, []() {
        if (QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier)) {
            Recoil::RecoilEngine::instance().toggleArmed();
        } else {
            Recoil::RecoilEngine::instance().requestOpenStudio(true);
        }
    });
    connect(&Recoil::RecoilEngine::instance(), &Recoil::RecoilEngine::hudStateChanged, this, [this]() {
        if (!m_nrtuiBtn) return;
        const bool armed = Recoil::RecoilEngine::instance().isArmed();
        m_nrtuiBtn->setProperty("toolActive", armed);
        repolishButton(m_nrtuiBtn);
    });

    // Logical button order so 2-column mode pairs related controls side-by-side
    m_orderedButtons = {
        m_nrtuiBtn, ui->fullScreenBtn, ui->rotateBtn,
        ui->screenShotBtn, ui->touchBtn,
        ui->volumeUpBtn, ui->volumeDownBtn,
        ui->openScreenBtn, ui->closeScreenBtn,
        ui->powerBtn, ui->expandNotifyBtn,
        ui->expandSettingsBtn, ui->clipboardBtn,
        ui->returnBtn, ui->homeBtn,
        ui->appSwitchBtn, ui->menuBtn,
        ui->groupControlBtn,
        ui->cameraTorchBtn, ui->cameraZoomInBtn, ui->cameraZoomOutBtn
    };

    // Detach buttons from the rigid single-column UI layout before replacing it
    if (QLayout *oldLayout = layout()) {
        while (QLayoutItem *item = oldLayout->takeAt(0)) {
            if (!item->widget()) {
                delete item;
            } else {
                delete item;
            }
        }
        delete oldLayout;
    }

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto *container = new QFrame(this);
    container->setObjectName(QStringLiteral("toolContainer"));
    rootLayout->addWidget(container);

    auto *containerLayout = new QVBoxLayout(container);
    containerLayout->setContentsMargins(5, 5, 5, 6);
    containerLayout->setSpacing(4);

    m_dragGrip = new QLabel(QStringLiteral("•••"), container);
    m_dragGrip->setObjectName(QStringLiteral("toolDragGrip"));
    m_dragGrip->setAlignment(Qt::AlignCenter);
    m_dragGrip->setFixedHeight(14);
    m_dragGrip->setCursor(Qt::OpenHandCursor);
    containerLayout->addWidget(m_dragGrip);

    m_scrollArea = new QScrollArea(container);
    m_scrollArea->setObjectName(QStringLiteral("toolScrollArea"));
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scrollArea->setFocusPolicy(Qt::NoFocus);

    m_gridHost = new QWidget(m_scrollArea);
    m_gridHost->setObjectName(QStringLiteral("toolGridHost"));
    m_gridLayout = new QGridLayout(m_gridHost);
    m_gridLayout->setContentsMargins(0, 0, 0, 0);
    m_gridLayout->setSpacing(4);
    m_gridLayout->setAlignment(Qt::AlignTop | Qt::AlignHCenter);

    for (QPushButton *btn : m_orderedButtons) {
        if (!btn) {
            continue;
        }
        btn->setParent(m_gridHost);
        btn->setProperty("toolIcon", true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setFixedSize(30, 30);
    }

    m_scrollArea->setWidget(m_gridHost);
    containerLayout->addWidget(m_scrollArea, 1);
}

void ToolForm::repolishButton(QPushButton *btn)
{
    if (!btn) {
        return;
    }
    btn->style()->unpolish(btn);
    btn->style()->polish(btn);
    btn->update();
}

void ToolForm::updateCameraMode()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    const bool camera = device && device->isCameraMode();
    const bool noVideo = device && device->isNoVideoMode();

    ui->screenShotBtn->setVisible(!noVideo);
    ui->groupControlBtn->setVisible(!camera);
    ui->expandNotifyBtn->setVisible(!camera);
    ui->expandSettingsBtn->setVisible(!camera);
    ui->rotateBtn->setVisible(!camera);
    ui->touchBtn->setVisible(!camera);
    ui->openScreenBtn->setVisible(!camera);
    ui->closeScreenBtn->setVisible(!camera);
    ui->powerBtn->setVisible(!camera);
    ui->volumeUpBtn->setVisible(!camera);
    ui->volumeDownBtn->setVisible(!camera);
    ui->appSwitchBtn->setVisible(!camera);
    ui->menuBtn->setVisible(!camera);
    ui->homeBtn->setVisible(!camera);
    ui->returnBtn->setVisible(!camera);
    ui->clipboardBtn->setVisible(!camera);
    ui->cameraTorchBtn->setVisible(camera);
    ui->cameraZoomOutBtn->setVisible(camera);
    ui->cameraZoomInBtn->setVisible(camera);
}

void ToolForm::initStyle()
{
    IconHelper *ih = IconHelper::Instance();
    if (m_nrtuiBtn) {
        ih->SetIcon(m_nrtuiBtn, QChar(0xf05b), 14);        // crosshairs (NRTUI No-Recoil)
        m_nrtuiBtn->setProperty("toolActive", Recoil::RecoilEngine::instance().isArmed());
    }
    ih->SetIcon(ui->fullScreenBtn, QChar(0xf0b2), 14);     // expand
    ih->SetIcon(ui->rotateBtn, QChar(0xf021), 14);         // rotate / refresh
    ih->SetIcon(ui->screenShotBtn, QChar(0xf030), 14);     // camera
    ih->SetIcon(ui->touchBtn, QChar(0xf25a), 14);          // hand pointer
    ih->SetIcon(ui->volumeUpBtn, QChar(0xf028), 14);       // volume up
    ih->SetIcon(ui->volumeDownBtn, QChar(0xf027), 14);     // volume down
    ih->SetIcon(ui->openScreenBtn, QChar(0xf06e), 14);     // eye open
    ih->SetIcon(ui->closeScreenBtn, QChar(0xf070), 14);    // eye slash
    ih->SetIcon(ui->powerBtn, QChar(0xf011), 14);          // power
    ih->SetIcon(ui->expandNotifyBtn, QChar(0xf103), 14);   // double angle down
    ih->SetIcon(ui->expandSettingsBtn, QChar(0xf013), 14); // cog / settings
    ih->SetIcon(ui->clipboardBtn, QChar(0xf0c5), 14);      // copy / clipboard
    ih->SetIcon(ui->returnBtn, QChar(0xf060), 14);         // arrow left
    ih->SetIcon(ui->homeBtn, QChar(0xf015), 14);           // home house
    ih->SetIcon(ui->appSwitchBtn, QChar(0xf24d), 14);      // recent apps
    ih->SetIcon(ui->menuBtn, QChar(0xf0c9), 14);           // menu bars
    ih->SetIcon(ui->groupControlBtn, QChar(0xf0c0), 14);   // group users
    ih->SetIcon(ui->cameraTorchBtn, QChar(0xf0eb), 14);    // torch bulb
    ih->SetIcon(ui->cameraZoomInBtn, QChar(0xf00e), 14);   // zoom in
    ih->SetIcon(ui->cameraZoomOutBtn, QChar(0xf010), 14);  // zoom out

    for (QPushButton *btn : m_orderedButtons) {
        repolishButton(btn);
    }
}

void ToolForm::applyTooltips()
{
    if (m_dragGrip) {
        m_dragGrip->setToolTip(makeToolTip(
            trPlus(QStringLiteral("Geser Toolbar"), QStringLiteral("Move Toolbar")),
            trPlus(QStringLiteral("Tarik untuk memindahkan toolbar. Dekatkan kembali ke sisi kanan layar agar otomatis menempel."),
                   QStringLiteral("Drag to move toolbar. Bring it near the right edge of the window to snap back."))));
    }
    if (m_nrtuiBtn) {
        m_nrtuiBtn->setToolTip(makeToolTip(
            QStringLiteral("⚡ Mouse Macro"),
            trPlus(QStringLiteral("Klik: Buka jendela floating Mouse Macro di samping layar game • Shift+Klik: Aktif/Nonaktif cepat (F1)."),
                   QStringLiteral("Click: Open floating Mouse Macro window beside the game • Shift+Click: Quick Arm/Disarm (F1)."))));
    }
    ui->fullScreenBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Layar Penuh (Ctrl+F)"), QStringLiteral("Full Screen (Ctrl+F)")),
        trPlus(QStringLiteral("Masuk atau keluar mode layar penuh."), QStringLiteral("Enter or exit full-screen mode."))));
    ui->rotateBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Putar Layar (Ctrl+R)"), QStringLiteral("Rotate Screen (Ctrl+R)")),
        trPlus(QStringLiteral("Ubah orientasi layar HP (potret / lanskap)."), QStringLiteral("Toggle phone screen orientation (portrait / landscape)."))));
    ui->screenShotBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Tangkapan Layar"), QStringLiteral("Screenshot")),
        trPlus(QStringLiteral("Ambil tangkapan layar dari perangkat Android."), QStringLiteral("Capture a screenshot from the Android device."))));
    ui->touchBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Tampilkan Sentuhan"), QStringLiteral("Show Taps")),
        trPlus(QStringLiteral("Aktif/nonaktifkan titik putih sentuhan (Show Taps) di layar HP."), QStringLiteral("Toggle white touch indicator dots on the phone screen."))));
    ui->volumeUpBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Volume Naik (Ctrl+↑)"), QStringLiteral("Volume Up (Ctrl+↑)")),
        trPlus(QStringLiteral("Naikkan volume media/perangkat HP."), QStringLiteral("Increase Android device volume."))));
    ui->volumeDownBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Volume Turun (Ctrl+↓)"), QStringLiteral("Volume Down (Ctrl+↓)")),
        trPlus(QStringLiteral("Turunkan volume media/perangkat HP."), QStringLiteral("Decrease Android device volume."))));
    ui->openScreenBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Nyalakan Layar HP"), QStringLiteral("Turn Phone Screen On")),
        trPlus(QStringLiteral("Aktifkan kembali tampilan layar fisik HP."), QStringLiteral("Wake the physical Android display back on."))));
    ui->closeScreenBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Matikan Layar HP (Ctrl+O)"), QStringLiteral("Turn Phone Screen Off (Ctrl+O)")),
        trPlus(QStringLiteral("Matikan panel layar HP untuk hemat daya saat mirroring."), QStringLiteral("Turn off the phone screen panel to save power."))));
    ui->powerBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Tombol Daya (Ctrl+P)"), QStringLiteral("Power Button (Ctrl+P)")),
        trPlus(QStringLiteral("Tekan tombol daya/kunci layar HP."), QStringLiteral("Press Android power / lock button."))));
    ui->expandNotifyBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Panel Notifikasi (Ctrl+N)"), QStringLiteral("Notification Panel (Ctrl+N)")),
        trPlus(QStringLiteral("Tarik turun bilah notifikasi Android."), QStringLiteral("Pull down the Android notification shade."))));
    ui->expandSettingsBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Pengaturan Cepat (Ctrl+Alt+N)"), QStringLiteral("Quick Settings (Ctrl+Alt+N)")),
        trPlus(QStringLiteral("Buka panel pengaturan cepat Android."), QStringLiteral("Expand Android Quick Settings panel."))));
    ui->clipboardBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Ambil Papan Klip HP"), QStringLiteral("Get Phone Clipboard")),
        trPlus(QStringLiteral("Salin teks clipboard dari HP ke Mac."), QStringLiteral("Copy clipboard text from Android to Mac."))));
    ui->returnBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Kembali / Back (Ctrl+B)"), QStringLiteral("Back (Ctrl+B)")),
        trPlus(QStringLiteral("Tekan tombol Back Android."), QStringLiteral("Send Android Back button."))));
    ui->homeBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Beranda / Home (Ctrl+H)"), QStringLiteral("Home (Ctrl+H)")),
        trPlus(QStringLiteral("Kembali ke layar Home Android."), QStringLiteral("Return to Android Home screen."))));
    ui->appSwitchBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Aplikasi Terbaru (Ctrl+S)"), QStringLiteral("Recent Apps (Ctrl+S)")),
        trPlus(QStringLiteral("Buka daftar aplikasi terbaru Android."), QStringLiteral("Open Android Recent Apps switcher."))));
    ui->menuBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Menu (Ctrl+M)"), QStringLiteral("Menu (Ctrl+M)")),
        trPlus(QStringLiteral("Kirim tombol Menu Android."), QStringLiteral("Send Android Menu key."))));
    ui->groupControlBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Kontrol Grup"), QStringLiteral("Group Control")),
        trPlus(QStringLiteral("Jadikan perangkat ini Host (merah) untuk kontrol banyak HP bersamaan."), QStringLiteral("Set this device as Host (red) to control multiple phones simultaneously."))));
    ui->cameraTorchBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Senter / Flash"), QStringLiteral("Camera Torch")),
        trPlus(QStringLiteral("Nyalakan atau matikan lampu flash kamera."), QStringLiteral("Toggle camera flash torch."))));
    ui->cameraZoomInBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Perbesar Kamera"), QStringLiteral("Camera Zoom In")),
        trPlus(QStringLiteral("Perbesar tampilan kamera."), QStringLiteral("Zoom camera view in."))));
    ui->cameraZoomOutBtn->setToolTip(makeToolTip(
        trPlus(QStringLiteral("Perkecil Kamera"), QStringLiteral("Camera Zoom Out")),
        trPlus(QStringLiteral("Perkecil tampilan kamera."), QStringLiteral("Zoom camera view out."))));
}

void ToolForm::relayoutButtons(int targetHeight)
{
    if (!m_gridLayout) {
        return;
    }

    QList<QPushButton *> activeBtns;
    for (QPushButton *btn : m_orderedButtons) {
        if (btn && !btn->isHidden()) {
            activeBtns.append(btn);
        }
    }
    if (activeBtns.isEmpty()) {
        return;
    }

    while (QLayoutItem *item = m_gridLayout->takeAt(0)) {
        delete item;
    }

    const int btnSize = 30;
    const int spacing = 4;
    const int chromeH = 32; // top/bottom container padding + drag grip + border
    const int availH = qMax(btnSize, targetHeight - chromeH);
    const int rowsPerCol = qMax(1, (availH + spacing) / (btnSize + spacing));

    int cols = (activeBtns.size() + rowsPerCol - 1) / rowsPerCol;
    cols = qBound(1, cols, 3);

    for (int i = 0; i < activeBtns.size(); ++i) {
        const int row = i / cols;
        const int col = i % cols;
        m_gridLayout->addWidget(activeBtns[i], row, col, Qt::AlignCenter);
    }

    const int totalRows = (activeBtns.size() + cols - 1) / cols;
    const int contentH = totalRows * btnSize + qMax(0, totalRows - 1) * spacing;
    const bool needsScroll = (contentH > availH);
    const int dockW = cols * btnSize + qMax(0, cols - 1) * spacing + 14 + (needsScroll ? 6 : 0);

    setFixedSize(dockW, targetHeight);
}

void ToolForm::syncWithStream()
{
    if (!m_streamWidget || m_syncing) {
        return;
    }
    m_syncing = true;

    const QRect streamGeo = m_streamWidget->geometry();
    const QRect streamFrame = m_streamWidget->frameGeometry();
    const int targetH = qMax(180, streamGeo.height());

    relayoutButtons(targetH);

    if (!m_userDetached) {
        int targetX = streamFrame.right() + 5;
        int targetY = streamGeo.top();

        QScreen *screen = m_streamWidget->screen();
        if (!screen) {
            screen = QGuiApplication::primaryScreen();
        }
        if (screen) {
            const QRect avail = screen->availableGeometry();
            if (targetX + width() > avail.right()) {
                targetX = streamFrame.left() - width() - 5;
            }
            if (targetX < avail.left()) {
                targetX = avail.left();
            }
            if (targetY + height() > avail.bottom()) {
                targetY = qMax(avail.top(), avail.bottom() - height());
            }
            if (targetY < avail.top()) {
                targetY = avail.top();
            }
        }
        move(targetX, targetY);
    }

    m_syncing = false;
}

bool ToolForm::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_streamWidget && event) {
        switch (event->type()) {
        case QEvent::Resize:
        case QEvent::Move:
        case QEvent::WindowStateChange:
            if (isVisible()) {
                syncWithStream();
            }
            return false;
        case QEvent::Show:
        case QEvent::WindowActivate:
            if (isVisible()) {
                syncWithStream();
                raise();
            }
            return false;
        case QEvent::Hide:
            hide();
            return false;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ToolForm::moveEvent(QMoveEvent *event)
{
    QWidget::moveEvent(event);
}

void ToolForm::updateGroupControl()
{
    ui->groupControlBtn->setProperty("toolHost", m_isHost);
    repolishButton(ui->groupControlBtn);
    GroupController::instance().updateDeviceState(m_serial);
}

void ToolForm::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
        m_dragPosition = event->globalPos() - frameGeometry().topLeft();
#else
        m_dragPosition = event->globalPosition().toPoint() - frameGeometry().topLeft();
#endif
        m_dragging = true;
        event->accept();
    }
}

void ToolForm::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        if (m_streamWidget) {
            const QRect streamFrame = m_streamWidget->frameGeometry();
            const int distRight = qAbs(pos().x() - (streamFrame.right() + 5));
            const int distLeft = qAbs((pos().x() + width()) - (streamFrame.left() - 5));
            if (distRight <= 35 || distLeft <= 35) {
                m_userDetached = false;
                syncWithStream();
            } else {
                m_userDetached = true;
            }
        }
    }
}

void ToolForm::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        m_syncing = true;
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
        move(event->globalPos() - m_dragPosition);
#else
        move(event->globalPosition().toPoint() - m_dragPosition);
#endif
        m_syncing = false;
        event->accept();
    }
}

void ToolForm::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    syncWithStream();
}

void ToolForm::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
}

void ToolForm::on_fullScreenBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }

    if (auto *vf = qobject_cast<VideoForm *>(parent())) {
        vf->switchFullScreen();
    }
}

void ToolForm::on_returnBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->postGoBack();
}

void ToolForm::on_homeBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->postGoHome();
}

void ToolForm::on_menuBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->postGoMenu();
}

void ToolForm::on_appSwitchBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->postAppSwitch();
}

void ToolForm::on_powerBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->postPower();
}

void ToolForm::on_screenShotBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->screenshot();
}

void ToolForm::on_volumeUpBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->postVolumeUp();
}

void ToolForm::on_volumeDownBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->postVolumeDown();
}

void ToolForm::on_closeScreenBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->setDisplayPower(false);
}

void ToolForm::on_expandNotifyBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->expandNotificationPanel();
}

void ToolForm::on_expandSettingsBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (device) {
        device->expandSettingsPanel();
    }
}

void ToolForm::on_rotateBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (device) {
        device->rotateDevice();
    }
}

void ToolForm::on_touchBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }

    m_showTouch = !m_showTouch;
    device->showTouch(m_showTouch);
    ui->touchBtn->setProperty("toolActive", m_showTouch);
    repolishButton(ui->touchBtn);
}

void ToolForm::on_cameraTorchBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device || !device->isCameraMode()) {
        return;
    }
    m_cameraTorch = !m_cameraTorch;
    device->setCameraTorch(m_cameraTorch);
    ui->cameraTorchBtn->setProperty("toolWarn", m_cameraTorch);
    repolishButton(ui->cameraTorchBtn);
}

void ToolForm::on_cameraZoomOutBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (device && device->isCameraMode()) {
        device->cameraZoomOut();
    }
}

void ToolForm::on_cameraZoomInBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (device && device->isCameraMode()) {
        device->cameraZoomIn();
    }
}

void ToolForm::on_groupControlBtn_clicked()
{
    m_isHost = !m_isHost;
    updateGroupControl();
}

void ToolForm::on_openScreenBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->setDisplayPower(true);
}

void ToolForm::on_clipboardBtn_clicked()
{
    auto device = qsc::IDeviceManage::getInstance().getDevice(m_serial);
    if (!device) {
        return;
    }
    device->requestDeviceClipboard();
}