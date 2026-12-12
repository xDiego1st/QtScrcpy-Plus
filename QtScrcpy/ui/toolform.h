#ifndef TOOLFORM_H
#define TOOLFORM_H

#include <QList>
#include <QPointer>
#include <QWidget>

#include "../QtScrcpyCore/include/QtScrcpyCore.h"
#include "magneticwidget.h"

class QGridLayout;
class QLabel;
class QPushButton;
class QScrollArea;

namespace Ui
{
    class ToolForm;
}

class Device;
class ToolForm : public MagneticWidget
{
    Q_OBJECT

public:
    explicit ToolForm(QWidget *adsorbWidget, AdsorbPositions adsorbPos);
    ~ToolForm();

    void setSerial(const QString& serial);
    bool isHost();
    void syncWithStream();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void moveEvent(QMoveEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;

    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private slots:
    void on_fullScreenBtn_clicked();
    void on_returnBtn_clicked();
    void on_homeBtn_clicked();
    void on_menuBtn_clicked();
    void on_appSwitchBtn_clicked();
    void on_powerBtn_clicked();
    void on_screenShotBtn_clicked();
    void on_volumeUpBtn_clicked();
    void on_volumeDownBtn_clicked();
    void on_closeScreenBtn_clicked();
    void on_expandNotifyBtn_clicked();
    void on_expandSettingsBtn_clicked();
    void on_rotateBtn_clicked();
    void on_touchBtn_clicked();
    void on_cameraTorchBtn_clicked();
    void on_cameraZoomOutBtn_clicked();
    void on_cameraZoomInBtn_clicked();
    void on_groupControlBtn_clicked();
    void on_openScreenBtn_clicked();
    void on_clipboardBtn_clicked();

private:
    void buildResponsiveLayout();
    void initStyle();
    void applyTooltips();
    void relayoutButtons(int targetHeight);
    void repolishButton(QPushButton *btn);
    void updateGroupControl();
    void updateCameraMode();

private:
    Ui::ToolForm *ui;
    QPointer<QWidget> m_streamWidget;
    QGridLayout *m_gridLayout = nullptr;
    QWidget *m_gridHost = nullptr;
    QScrollArea *m_scrollArea = nullptr;
    QLabel *m_dragGrip = nullptr;
    QPushButton *m_nrtuiBtn = nullptr;
    QList<QPushButton *> m_orderedButtons;
    QPoint m_dragPosition;
    QString m_serial;
    bool m_showTouch = false;
    bool m_cameraTorch = false;
    bool m_isHost = false;
    bool m_userDetached = false;
    bool m_syncing = false;
    bool m_dragging = false;
};

#endif // TOOLFORM_H
