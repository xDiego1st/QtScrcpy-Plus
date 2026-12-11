#ifndef SPRAYCANVASWIDGET_H
#define SPRAYCANVASWIDGET_H

#include <QVector>
#include <QWidget>

#include "recoilmodels.h"

namespace Recoil {

class SprayCanvasWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SprayCanvasWidget(QWidget *parent = nullptr);

    void setPredictedTrajectory(const QVector<TrajectoryPoint> &pts);
    void setTelemetry(const RecoilTelemetry &snap);

    QSize minimumSizeHint() const override { return QSize(240, 260); }
    QSize sizeHint() const override { return QSize(300, 320); }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<TrajectoryPoint> m_predicted;
    RecoilTelemetry m_snap;
};

} // namespace Recoil

#endif // SPRAYCANVASWIDGET_H
