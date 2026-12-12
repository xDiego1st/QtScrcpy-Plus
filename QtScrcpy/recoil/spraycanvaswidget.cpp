#include "spraycanvaswidget.h"
#include "i18n.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <cmath>

namespace Recoil {

namespace {

QColor stageColor(int stageIdx)
{
    switch ((stageIdx - 1) % 4) {
    case 0: return QColor(56, 189, 248);  // Cyber Cyan
    case 1: return QColor(52, 211, 153);  // Neon Emerald
    case 2: return QColor(251, 191, 36);  // Tactical Amber
    default: return QColor(168, 85, 247); // Neon Violet
    }
}

} // namespace

SprayCanvasWidget::SprayCanvasWidget(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumHeight(250);
    connect(&AppI18n::instance(), &AppI18n::languageChanged, this, QOverload<>::of(&QWidget::update));
}

void SprayCanvasWidget::setPredictedTrajectory(const QVector<TrajectoryPoint> &pts)
{
    m_predicted = pts;
    update();
}

void SprayCanvasWidget::setTelemetry(const RecoilTelemetry &snap)
{
    m_snap = snap;
    update();
}

void SprayCanvasWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = rect().adjusted(2, 2, -2, -2);

    // Obsidian tactical canvas background
    p.setBrush(QColor(8, 12, 20));
    p.setPen(QPen(QColor(36, 50, 74), 1.2));
    p.drawRoundedRect(r, 10, 10);

    // Subtle tactical grid
    p.setPen(QPen(QColor(30, 44, 68, 95), 1.0));
    const int cols = 8;
    const int rows = 8;
    for (int i = 1; i < cols; ++i) {
        const double x = r.left() + r.width() * i / cols;
        p.drawLine(QPointF(x, r.top() + 26), QPointF(x, r.bottom() - 28));
    }
    for (int j = 1; j < rows; ++j) {
        const double y = r.top() + 26 + (r.height() - 54) * j / rows;
        p.drawLine(QPointF(r.left() + 8, y), QPointF(r.right() - 8, y));
    }

    // Compute bounds across predicted + live trail
    double maxAbsX = 20.0;
    double minY = 0.0;
    double maxY = 80.0;

    for (const TrajectoryPoint &pt : m_predicted) {
        maxAbsX = qMax(maxAbsX, std::fabs(pt.x) + 12.0);
        minY = qMin(minY, pt.y);
        maxY = qMax(maxY, pt.y);
    }
    for (const QPointF &pt : m_snap.liveTrail) {
        maxAbsX = qMax(maxAbsX, std::fabs(pt.x()) + 12.0);
        minY = qMin(minY, pt.y());
        maxY = qMax(maxY, pt.y());
    }

    const double spanY = qMax(50.0, maxY - minY);
    const QRectF plot = r.adjusted(18, 38, -18, -36);
    const double originX = plot.center().x();
    const double originY = plot.top() + (-minY / spanY) * plot.height();

    auto toScreen = [&](double vx, double vy) -> QPointF {
        const double sx = originX + (vx / maxAbsX) * (plot.width() * 0.45);
        const double sy = originY + (vy / spanY) * plot.height();
        return QPointF(qBound(plot.left(), sx, plot.right()),
                       qBound(plot.top(), sy, plot.bottom()));
    };

    // Origin crosshair
    p.setPen(QPen(QColor(148, 163, 184, 140), 1.0, Qt::DashLine));
    p.drawLine(QPointF(plot.left(), originY), QPointF(plot.right(), originY));
    p.drawLine(QPointF(originX, plot.top()), QPointF(originX, plot.bottom()));

    // Predicted trajectory segments colored by stage
    if (m_predicted.size() >= 2) {
        for (int i = 1; i < m_predicted.size(); ++i) {
            const QPointF a = toScreen(m_predicted.at(i - 1).x, m_predicted.at(i - 1).y);
            const QPointF b = toScreen(m_predicted.at(i).x, m_predicted.at(i).y);
            QPen pen(stageColor(m_predicted.at(i).stageIndex), 2.0, Qt::DotLine);
            p.setPen(pen);
            p.drawLine(a, b);
        }
        // End marker
        const QPointF endPt = toScreen(m_predicted.last().x, m_predicted.last().y);
        p.setBrush(stageColor(m_predicted.last().stageIndex));
        p.setPen(Qt::NoPen);
        p.drawEllipse(endPt, 3.5, 3.5);
    }

    // Live burst trail
    if (m_snap.liveTrail.size() >= 2) {
        const QColor liveCol = m_snap.firing ? QColor(244, 63, 94) : QColor(52, 211, 153);
        QPainterPath path;
        path.moveTo(toScreen(m_snap.liveTrail.first().x(), m_snap.liveTrail.first().y()));
        for (int i = 1; i < m_snap.liveTrail.size(); ++i) {
            path.lineTo(toScreen(m_snap.liveTrail.at(i).x(), m_snap.liveTrail.at(i).y()));
        }
        p.setPen(QPen(liveCol, 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);

        const QPointF head = toScreen(m_snap.liveTrail.last().x(), m_snap.liveTrail.last().y());
        p.setBrush(liveCol);
        p.setPen(QPen(Qt::white, 1.4));
        p.drawEllipse(head, 4.5, 4.5);
    }

    // Origin dot
    p.setBrush(QColor(56, 189, 248));
    p.setPen(QPen(QColor(11, 15, 23), 1.5));
    p.drawEllipse(QPointF(originX, originY), 4.2, 4.2);

    // Top telemetry header bar
    QFont mono(QStringLiteral("Menlo"), 10);
    mono.setBold(true);
    p.setFont(mono);
    p.setPen(QColor(56, 189, 248));
    p.drawText(QRectF(r.left() + 10, r.top() + 6, r.width() - 20, 18),
               Qt::AlignLeft | Qt::AlignVCenter,
               trPlus(QStringLiteral("LINTASAN SPRAY 2D • %1 (%2)"),
                      QStringLiteral("2D SPRAY TRAJECTORY • %1 (%2)"))
                   .arg(m_snap.presetName, m_snap.scopeName));

    // Bottom live stats bar
    p.setPen(QColor(148, 163, 184));
    const QString stats = trPlus(
        QStringLiteral("Tarikan: %1 px/dtk  •  Durasi: %2 ms  •  ΔY: %3  •  Tahap %4"),
        QStringLiteral("Pull: %1 px/s  •  Burst: %2 ms  •  ΔY: %3  •  Stage %4"))
        .arg(qRound(m_snap.pullRateY))
        .arg(qRound(m_snap.burstMs))
        .arg(m_snap.totalPulledY, 0, 'f', 1)
        .arg(m_snap.activeStage);
    p.drawText(QRectF(r.left() + 10, r.bottom() - 24, r.width() - 20, 18),
               Qt::AlignCenter, stats);
}

} // namespace Recoil
