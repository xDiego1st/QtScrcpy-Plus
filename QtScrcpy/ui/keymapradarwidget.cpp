#include "keymapradarwidget.h"
#include "i18n.h"

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <cmath>

namespace {

QColor modeColor(const QString &modeCode)
{
    if (modeCode == QStringLiteral("DOUBLE")) return QColor(QStringLiteral("#A78BFA")); // Violet
    if (modeCode == QStringLiteral("DRAG")) return QColor(QStringLiteral("#FBBF24"));   // Amber
    if (modeCode == QStringLiteral("SWITCH")) return QColor(QStringLiteral("#34D399")); // Emerald
    return QColor(QStringLiteral("#38BDF8"));                                           // Cyber Cyan
}

} // namespace

KeymapRadarWidget::KeymapRadarWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(310, 200);
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    auto applyTip = [this]() {
        setToolTip(trPlus(
            QStringLiteral("<b>Radar Layar HP 16:9 Interaktif</b><br/>"
                           "• Klik titik untuk memilih tombol di tabel<br/>"
                           "• Klik area kosong atau geser titik untuk mengubah koordinat <b>(X, Y)</b><br/>"
                           "• Klik kanan (atau Shift+Klik) pada mode <b>Geser / Swipe</b> untuk mengatur titik akhir"),
            QStringLiteral("<b>Interactive 16:9 Phone Screen Radar</b><br/>"
                           "• Click a dot to select that key in the table<br/>"
                           "• Click empty area or drag a dot to set <b>(X, Y)</b> coordinates<br/>"
                           "• Right-click (or Shift+Click) in <b>Swipe/Drag</b> mode to set end point")));
    };
    applyTip();
    connect(&AppI18n::instance(), &AppI18n::languageChanged, this, [this, applyTip]() {
        applyTip();
        update();
    });
}

QSize KeymapRadarWidget::sizeHint() const
{
    return QSize(360, 225);
}

void KeymapRadarWidget::setNodes(const QVector<KeymapRadarNode> &nodes)
{
    m_nodes = nodes;
    update();
}

void KeymapRadarWidget::setSelectedJsonIndex(int jsonIndex)
{
    m_selectedJsonIndex = jsonIndex;
    update();
}

void KeymapRadarWidget::setDraftPosition(double x, double y, bool isDragMode, double endX, double endY)
{
    m_draftPos = QPointF(qBound(0.01, x, 0.99), qBound(0.01, y, 0.99));
    m_draftEndPos = QPointF(qBound(0.01, endX, 0.99), qBound(0.01, endY, 0.99));
    m_draftIsDrag = isDragMode;
    m_hasDraft = true;
    update();
}

void KeymapRadarWidget::setSteerWheel(bool present, QPointF center, double radiusX, double radiusY)
{
    m_hasSteer = present;
    m_steerCenter = center;
    m_steerRadiusX = qBound(0.04, radiusX, 0.35);
    m_steerRadiusY = qBound(0.04, radiusY, 0.40);
    update();
}

void KeymapRadarWidget::setCameraAnchor(QPointF anchor)
{
    m_cameraAnchor = QPointF(qBound(0.05, anchor.x(), 0.95), qBound(0.05, anchor.y(), 0.95));
    update();
}

QRectF KeymapRadarWidget::phoneScreenRect() const
{
    const QRectF avail = QRectF(rect()).adjusted(10.0, 8.0, -10.0, -24.0);
    if (avail.width() <= 20.0 || avail.height() <= 20.0) {
        return avail;
    }
    constexpr double kAspect = 16.0 / 9.0;
    double w = avail.width();
    double h = w / kAspect;
    if (h > avail.height()) {
        h = avail.height();
        w = h * kAspect;
    }
    const double x = avail.center().x() - w * 0.5;
    const double y = avail.center().y() - h * 0.5;
    return QRectF(x, y, w, h);
}

QPointF KeymapRadarWidget::normToScreen(const QPointF &norm, const QRectF &screen) const
{
    return QPointF(
        screen.left() + qBound(0.0, norm.x(), 1.0) * screen.width(),
        screen.top() + qBound(0.0, norm.y(), 1.0) * screen.height());
}

QPointF KeymapRadarWidget::screenToNorm(const QPointF &pt, const QRectF &screen) const
{
    if (screen.width() <= 1.0 || screen.height() <= 1.0) {
        return QPointF(0.5, 0.5);
    }
    const double nx = qBound(0.01, (pt.x() - screen.left()) / screen.width(), 0.99);
    const double ny = qBound(0.01, (pt.y() - screen.top()) / screen.height(), 0.99);
    return QPointF(std::round(nx * 1000.0) / 1000.0, std::round(ny * 1000.0) / 1000.0);
}

int KeymapRadarWidget::hitTestNode(const QPointF &pt, const QRectF &screen) const
{
    int bestIdx = -1;
    double bestDist2 = 16.0 * 16.0;
    for (const KeymapRadarNode &n : m_nodes) {
        const QPointF p = normToScreen(n.pos, screen);
        const double dx = pt.x() - p.x();
        const double dy = pt.y() - p.y();
        const double d2 = dx * dx + dy * dy;
        if (d2 <= bestDist2) {
            bestDist2 = d2;
            bestIdx = n.jsonIndex;
        }
    }
    return bestIdx;
}

void KeymapRadarWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF scr = phoneScreenRect();
    const QRectF bezel = scr.adjusted(-5.0, -5.0, 5.0, 5.0);

    // Outer phone chassis bezel
    p.setPen(QPen(QColor(56, 189, 248, 95), 1.4));
    p.setBrush(QColor(QStringLiteral("#0B111E")));
    p.drawRoundedRect(bezel, 14.0, 14.0);

    // Inner phone display surface
    QLinearGradient bgGrad(scr.topLeft(), scr.bottomRight());
    bgGrad.setColorAt(0.0, QColor(QStringLiteral("#0E1729")));
    bgGrad.setColorAt(1.0, QColor(QStringLiteral("#09131F")));
    p.setPen(QPen(QColor(36, 53, 82, 160), 1.0));
    p.setBrush(bgGrad);
    p.drawRoundedRect(scr, 9.0, 9.0);

    // Clip grid and interior elements inside the phone display
    p.save();
    QPainterPath clipPath;
    clipPath.addRoundedRect(scr, 9.0, 9.0);
    p.setClipPath(clipPath);

    // Subtle 4x4 tactical grid
    QPen gridPen(QColor(148, 163, 184, 28), 1.0, Qt::DashLine);
    p.setPen(gridPen);
    for (int i = 1; i < 4; ++i) {
        const double gx = scr.left() + scr.width() * (i / 4.0);
        const double gy = scr.top() + scr.height() * (i / 4.0);
        p.drawLine(QPointF(gx, scr.top()), QPointF(gx, scr.bottom()));
        p.drawLine(QPointF(scr.left(), gy), QPointF(scr.right(), gy));
    }

    // Subtle left-side landscape notch pill
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(5, 9, 16, 190));
    p.drawRoundedRect(QRectF(scr.left() + 3.0, scr.center().y() - 16.0, 4.0, 32.0), 2.0, 2.0);

    // WASD Joystick ring
    if (m_hasSteer) {
        const QPointF sc = normToScreen(m_steerCenter, scr);
        const double rx = qMax(18.0, m_steerRadiusX * scr.width());
        const double ry = qMax(18.0, m_steerRadiusY * scr.height());
        p.setPen(QPen(QColor(52, 211, 153, 130), 1.2, Qt::DashLine));
        p.setBrush(QColor(52, 211, 153, 24));
        p.drawEllipse(sc, rx, ry);

        QFont wf = font();
        wf.setPointSizeF(8.5);
        wf.setBold(true);
        p.setFont(wf);
        p.setPen(QColor(52, 211, 153, 210));
        p.drawText(QRectF(sc.x() - 26.0, sc.y() - 9.0, 52.0, 18.0), Qt::AlignCenter, QStringLiteral("WASD"));
    }

    // 360 Camera anchor reticle
    {
        const QPointF cam = normToScreen(m_cameraAnchor, scr);
        p.setPen(QPen(QColor(148, 163, 184, 150), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(cam, 7.0, 7.0);
        p.drawLine(QPointF(cam.x() - 10.0, cam.y()), QPointF(cam.x() + 10.0, cam.y()));
        p.drawLine(QPointF(cam.x(), cam.y() - 10.0), QPointF(cam.x(), cam.y() + 10.0));
        QFont cf = font();
        cf.setPointSizeF(7.5);
        cf.setBold(true);
        p.setFont(cf);
        p.setPen(QColor(148, 163, 184, 180));
        p.drawText(QRectF(cam.x() + 9.0, cam.y() - 8.0, 44.0, 16.0), Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("CAM"));
    }

    // Selected/active node alignment crosshair guides
    QString selectedLabel;
    QPointF activeNorm = m_draftPos;
    bool hasActiveGuide = m_hasDraft;
    for (const KeymapRadarNode &n : m_nodes) {
        if (n.jsonIndex == m_selectedJsonIndex) {
            selectedLabel = n.comment.isEmpty() ? n.keyLabel : n.comment;
            activeNorm = m_hasDraft ? m_draftPos : n.pos;
            hasActiveGuide = true;
            break;
        }
    }

    if (hasActiveGuide) {
        const QPointF gp = normToScreen(activeNorm, scr);
        p.setPen(QPen(QColor(56, 189, 248, 85), 1.0, Qt::DotLine));
        p.drawLine(QPointF(scr.left(), gp.y()), QPointF(scr.right(), gp.y()));
        p.drawLine(QPointF(gp.x(), scr.top()), QPointF(gp.x(), scr.bottom()));
    }

    QFont keyFont = font();
    keyFont.setPointSizeF(8.0);
    keyFont.setBold(true);
    p.setFont(keyFont);
    QFontMetrics fm(keyFont);

    auto drawNodePill = [&](const QPointF &normPos, const QPointF &normEndPos,
                            const QString &label, const QString &mode, bool selected) {
        const QColor col = modeColor(mode);
        const QPointF sp = normToScreen(normPos, scr);

        if (mode == QStringLiteral("DRAG")) {
            const QPointF ep = normToScreen(normEndPos, scr);
            p.setPen(QPen(col, selected ? 2.0 : 1.3, Qt::DashLine));
            p.drawLine(sp, ep);
            p.setBrush(col);
            p.setPen(Qt::NoPen);
            p.drawEllipse(ep, selected ? 4.5 : 3.2, selected ? 4.5 : 3.2);
        }

        QString shortTxt = label;
        if (shortTxt.length() > 6) {
            shortTxt = shortTxt.left(5) + QStringLiteral("…");
        }
        const int tw = fm.horizontalAdvance(shortTxt);
        const double pw = qMax(20.0, static_cast<double>(tw) + 10.0);
        const double ph = 17.0;
        const QRectF pill(sp.x() - pw * 0.5, sp.y() - ph * 0.5, pw, ph);

        if (selected) {
            p.setPen(QPen(QColor(col.red(), col.green(), col.blue(), 120), 2.2));
            p.setBrush(QColor(col.red(), col.green(), col.blue(), 42));
            p.drawRoundedRect(pill.adjusted(-4.0, -4.0, 4.0, 4.0), 10.0, 10.0);
        }

        p.setPen(QPen(col, selected ? 1.8 : 1.1));
        p.setBrush(selected ? col : QColor(11, 17, 30, 215));
        p.drawRoundedRect(pill, 7.5, 7.5);

        p.setPen(selected ? QColor(QStringLiteral("#06101B")) : QColor(QStringLiteral("#F1F5F9")));
        p.drawText(pill, Qt::AlignCenter, shortTxt);
    };

    // Draw unselected nodes first, selected node on top
    for (const KeymapRadarNode &n : m_nodes) {
        if (n.jsonIndex == m_selectedJsonIndex) continue;
        drawNodePill(n.pos, n.endPos, n.keyLabel, n.modeCode, false);
    }

    bool drewSelected = false;
    for (const KeymapRadarNode &n : m_nodes) {
        if (n.jsonIndex == m_selectedJsonIndex) {
            const QPointF pPos = m_hasDraft ? m_draftPos : n.pos;
            const QPointF pEnd = (m_hasDraft && m_draftIsDrag) ? m_draftEndPos : n.endPos;
            const QString mode = m_hasDraft && m_draftIsDrag ? QStringLiteral("DRAG") : n.modeCode;
            drawNodePill(pPos, pEnd, n.keyLabel, mode, true);
            drewSelected = true;
            break;
        }
    }
    if (!drewSelected && m_hasDraft) {
        drawNodePill(m_draftPos, m_draftEndPos, QStringLiteral("+"),
                     m_draftIsDrag ? QStringLiteral("DRAG") : QStringLiteral("CLICK"), true);
    }

    // Corner HUD pills inside screen bezel
    QFont hudFont = font();
    hudFont.setPointSizeF(8.0);
    hudFont.setBold(true);
    p.setFont(hudFont);
    if (!selectedLabel.isEmpty()) {
        const QString badge = QStringLiteral("● ") + selectedLabel;
        const QRectF bRect(scr.left() + 8.0, scr.top() + 6.0,
                           qMin(scr.width() * 0.55, static_cast<double>(QFontMetrics(hudFont).horizontalAdvance(badge)) + 16.0), 18.0);
        p.setPen(QPen(QColor(56, 189, 248, 120), 1.0));
        p.setBrush(QColor(7, 11, 18, 200));
        p.drawRoundedRect(bRect, 6.0, 6.0);
        p.setPen(QColor(QStringLiteral("#E2E8F0")));
        p.drawText(bRect.adjusted(6, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, badge);
    }
    if (hasActiveGuide) {
        const QString coord = QStringLiteral("X:%1  Y:%2")
                                  .arg(activeNorm.x(), 0, 'f', 3)
                                  .arg(activeNorm.y(), 0, 'f', 3);
        const double cw = static_cast<double>(QFontMetrics(hudFont).horizontalAdvance(coord)) + 14.0;
        const QRectF cRect(scr.right() - cw - 8.0, scr.bottom() - 23.0, cw, 18.0);
        p.setPen(QPen(QColor(56, 189, 248, 120), 1.0));
        p.setBrush(QColor(7, 11, 18, 205));
        p.drawRoundedRect(cRect, 6.0, 6.0);
        p.setPen(QColor(QStringLiteral("#38BDF8")));
        p.drawText(cRect, Qt::AlignCenter, coord);
    }

    p.restore();

    // Footer legend below bezel
    QFont legFont = font();
    legFont.setPointSizeF(8.2);
    p.setFont(legFont);
    p.setPen(QColor(148, 163, 184, 210));
    const QRectF foot(10.0, scr.bottom() + 6.0, width() - 20.0, 16.0);
    p.drawText(foot, Qt::AlignCenter,
               trPlus(QStringLiteral("Radar Layar 16:9 • Klik titik = pilih • Klik / geser layar = atur (X, Y)"),
                      QStringLiteral("16:9 Screen Radar • Click dot = select • Click / drag screen = set (X, Y)")));
}

void KeymapRadarWidget::mousePressEvent(QMouseEvent *event)
{
    if (!event) return;
    const QRectF scr = phoneScreenRect();
    const QPointF pt = event->pos();
    if (!scr.adjusted(-8.0, -8.0, 8.0, 8.0).contains(pt)) {
        return;
    }

    const bool wantEndPos = m_draftIsDrag
        && (event->button() == Qt::RightButton
            || (event->button() == Qt::LeftButton && event->modifiers().testFlag(Qt::ShiftModifier)));
    if (wantEndPos) {
        m_draggingEnd = true;
        m_draggingPos = false;
        const QPointF norm = screenToNorm(pt, scr);
        m_draftEndPos = norm;
        m_hasDraft = true;
        emit endPositionEdited(norm.x(), norm.y());
        update();
        return;
    }

    if (event->button() != Qt::LeftButton) {
        return;
    }

    m_pressScreenPos = pt;
    m_dragMoved = false;
    const int hitIdx = hitTestNode(pt, scr);
    if (hitIdx >= 0) {
        m_pressedOnNode = true;
        m_draggingPos = true;
        if (hitIdx != m_selectedJsonIndex) {
            m_selectedJsonIndex = hitIdx;
            emit nodeSelected(hitIdx);
        }
        update();
        return;
    }

    m_pressedOnNode = false;
    m_draggingPos = true;
    const QPointF norm = screenToNorm(pt, scr);
    m_draftPos = norm;
    m_hasDraft = true;
    emit positionEdited(norm.x(), norm.y());
    update();
}

void KeymapRadarWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!event || (!m_draggingPos && !m_draggingEnd)) {
        return;
    }
    const QRectF scr = phoneScreenRect();
    const QPointF pt = event->pos();

    if (m_draggingEnd) {
        const QPointF norm = screenToNorm(pt, scr);
        m_draftEndPos = norm;
        m_hasDraft = true;
        emit endPositionEdited(norm.x(), norm.y());
        update();
        return;
    }

    if (m_pressedOnNode && !m_dragMoved) {
        if ((pt - m_pressScreenPos).manhattanLength() < 4.0) {
            return;
        }
        m_dragMoved = true;
    }

    const QPointF norm = screenToNorm(pt, scr);
    m_draftPos = norm;
    m_hasDraft = true;
    emit positionEdited(norm.x(), norm.y());
    update();
}

void KeymapRadarWidget::mouseReleaseEvent(QMouseEvent * /*event*/)
{
    m_draggingPos = false;
    m_draggingEnd = false;
    m_pressedOnNode = false;
    m_dragMoved = false;
}
