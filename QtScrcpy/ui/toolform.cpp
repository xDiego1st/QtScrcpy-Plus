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

    auto *dragGrip = new QLabel(QStringLiteral("•••"), container);
    dragGrip->setObjectName(QStringLiteral("toolDragGrip"));
    dragGrip->setAlignment(Qt::AlignCenter);
    dragGrip->setFixedHeight(14);
    dragGrip->setCursor(Qt::OpenHandCursor);
    dragGrip->setToolTip(makeToolTip(
        QStringLiteral("Geser Toolbar"),
        QStringLiteral("Tarik untuk memindahkan toolbar. Dekatkan kembali ke sisi kanan stream agar otomatis menempel.")));
    containerLayout->addWidget(dragGrip);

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
    if (m_nrtuiBtn) {
        m_nrtuiBtn->setToolTip(makeToolTip(
            QStringLiteral("⚡ NRTUI No-Recoil Studio"),
            QStringLiteral("Klik: Buka jendela floating NRTUI di samping layar game • Shift+Klik: Arm/Disarm cepat (F1).")));
    }
    ui->fullScreenBtn->setToolTip(makeToolTip(QStringLiteral("Layar Penuh (Ctrl+F)"), QStringLiteral("Masuk atau keluar mode fullscreen stream.")));
    ui->rotateBtn->setToolTip(makeToolTip(QStringLiteral("Putar Layar (Ctrl+R)"), QStringLiteral("Ubah orientasi layar HP (portrait / landscape).")));
    ui->screenShotBtn->setToolTip(makeToolTip(QStringLiteral("Screenshot"), QStringLiteral("Ambil tangkapan layar dari perangkat Android.")));
    ui->touchBtn->setToolTip(makeToolTip(QStringLiteral("Tampilkan Sentuhan"), QStringLiteral("Toggle titik putih sentuhan (Show Taps) di layar HP.")));
    ui->volumeUpBtn->setToolTip(makeToolTip(QStringLiteral("Volume Naik (Ctrl+↑)"), QStringLiteral("Naikkan volume media/perangkat HP.")));
    ui->volumeDownBtn->setToolTip(makeToolTip(QStringLiteral("Volume Turun (Ctrl+↓)"), QStringLiteral("Turunkan volume media/perangkat HP.")));
    ui->openScreenBtn->setToolTip(makeToolTip(QStringLiteral("Nyalakan Layar HP"), QStringLiteral("Aktifkan kembali tampilan layar fisik HP.")));
    ui->closeScreenBtn->setToolTip(makeToolTip(QStringLiteral("Matikan Layar HP (Ctrl+O)"), QStringLiteral("Matikan panel layar HP untuk hemat daya saat mirroring.")));
    ui->powerBtn->setToolTip(makeToolTip(QStringLiteral("Tombol Power (Ctrl+P)"), QStringLiteral("Tekan tombol daya/kunci layar HP.")));
    ui->expandNotifyBtn->setToolTip(makeToolTip(QStringLiteral("Panel Notifikasi (Ctrl+N)"), QStringLiteral("Tarik turun bilah notifikasi Android.")));
    ui->expandSettingsBtn->setToolTip(makeToolTip(QStringLiteral("Quick Settings (Ctrl+Alt+N)"), QStringLiteral("Buka panel pengaturan cepat Android.")));
    ui->clipboardBtn->setToolTip(makeToolTip(QStringLiteral("Ambil Clipboard HP"), QStringLiteral("Salin teks clipboard dari HP ke Mac.")));
    ui->returnBtn->setToolTip(makeToolTip(QStringLiteral("Kembali / Back (Ctrl+B)"), QStringLiteral("Tekan tombol Back Android.")));
    ui->homeBtn->setToolTip(makeToolTip(QStringLiteral("Beranda / Home (Ctrl+H)"), QStringLiteral("Kembali ke layar Home Android.")));
    ui->appSwitchBtn->setToolTip(makeToolTip(QStringLiteral("Recent Apps (Ctrl+S)"), QStringLiteral("Buka daftar aplikasi terbaru Android.")));
    ui->menuBtn->setToolTip(makeToolTip(QStringLiteral("Menu (Ctrl+M)"), QStringLiteral("Kirim tombol Menu Android.")));
    ui->groupControlBtn->setToolTip(makeToolTip(QStringLiteral("Group Control"), QStringLiteral("Jadikan perangkat ini Host (merah) untuk kontrol banyak HP bersamaan.")));
    ui->cameraTorchBtn->setToolTip(makeToolTip(QStringLiteral("Flash / Senter"), QStringLiteral("Nyalakan atau matikan lampu flash kamera.")));
    ui->cameraZoomInBtn->setToolTip(makeToolTip(QStringLiteral("Zoom In Kamera"), QStringLiteral("Perbesar tampilan kamera.")));
    ui->cameraZoomOutBtn->setToolTip(makeToolTip(QStringLiteral("Zoom Out Kamera"), QStringLiteral("Perkecil tampilan kamera.")));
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