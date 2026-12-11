#ifndef KEYMAPRADARWIDGET_H
#define KEYMAPRADARWIDGET_H

#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVector>
#include <QWidget>

struct KeymapRadarNode {
    int jsonIndex = -1;
    QString comment;
    QString keyLabel;
    QString modeCode; // CLICK | DOUBLE | DRAG | SWITCH
    QPointF pos;      // normalized 0..1
    QPointF endPos;   // normalized 0..1 (for DRAG)
};

class KeymapRadarWidget : public QWidget
{
    Q_OBJECT
public:
    explicit KeymapRadarWidget(QWidget *parent = nullptr);

    void setNodes(const QVector<KeymapRadarNode> &nodes);
    void setSelectedJsonIndex(int jsonIndex);
    void setDraftPosition(double x, double y, bool isDragMode, double endX, double endY);
    void setSteerWheel(bool present, QPointF center, double radiusX, double radiusY);
    void setCameraAnchor(QPointF anchor);

    QSize sizeHint() const override;

signals:
    void nodeSelected(int jsonIndex);
    void positionEdited(double x, double y);
    void endPositionEdited(double endX, double endY);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QRectF phoneScreenRect() const;
    QPointF normToScreen(const QPointF &norm, const QRectF &screen) const;
    QPointF screenToNorm(const QPointF &pt, const QRectF &screen) const;
    int hitTestNode(const QPointF &pt, const QRectF &screen) const;

    QVector<KeymapRadarNode> m_nodes;
    int m_selectedJsonIndex = -1;
    QPointF m_draftPos = QPointF(0.5, 0.5);
    QPointF m_draftEndPos = QPointF(0.5, 0.36);
    bool m_draftIsDrag = false;
    bool m_hasDraft = false;

    bool m_hasSteer = false;
    QPointF m_steerCenter = QPointF(0.164, 0.745);
    double m_steerRadiusX = 0.10;
    double m_steerRadiusY = 0.19;
    QPointF m_cameraAnchor = QPointF(0.643, 0.344);

    bool m_draggingPos = false;
    bool m_draggingEnd = false;
    bool m_dragMoved = false;
    bool m_pressedOnNode = false;
    QPointF m_pressScreenPos;
};

#endif // KEYMAPRADARWIDGET_H
