#include <cmath>
#include <QDebug>
#include <QCursor>
#include <QGuiApplication>
#include <QTimer>
#include <QTime>
#include <QDateTime>
#include <QRandomGenerator>

#ifdef Q_OS_MACOS
#include <CoreGraphics/CoreGraphics.h>
#endif

#include "inputconvertgame.h"

#define CURSOR_POS_CHECK 50
static constexpr int TOUCH_NS_MOUSE   = 0x20000000;
static constexpr int TOUCH_NS_WHEEL   = 0x30000000;
static constexpr int TOUCH_KEY_CAMERA = 0x40000001;

InputConvertGame::InputConvertGame(Controller *controller) : InputConvertNormal(controller) {
    for (int i = 0; i < MULTI_TOUCH_MAX_NUM; ++i) {
        m_lastTouchPos[i] = QPoint(-1, -1);
    }
    m_ctrlSteerWheel.delayData.timer = new QTimer(this);
    m_ctrlSteerWheel.delayData.timer->setTimerType(Qt::PreciseTimer);
    m_ctrlSteerWheel.delayData.timer->setSingleShot(true);
    connect(m_ctrlSteerWheel.delayData.timer, &QTimer::timeout, this, &InputConvertGame::onSteerWheelTimer);

    m_ctrlMouseMove.reanchorTimer = new QTimer(this);
    m_ctrlMouseMove.reanchorTimer->setTimerType(Qt::PreciseTimer);
    m_ctrlMouseMove.reanchorTimer->setSingleShot(true);
    connect(m_ctrlMouseMove.reanchorTimer, &QTimer::timeout, this, &InputConvertGame::onMouseMoveReanchorTimer);

    m_ctrlMouseMove.smoothTimer = new QTimer(this);
    m_ctrlMouseMove.smoothTimer->setTimerType(Qt::PreciseTimer);
    m_ctrlMouseMove.smoothTimer->setInterval(2);
    connect(m_ctrlMouseMove.smoothTimer, &QTimer::timeout, this, &InputConvertGame::onMouseMoveSmoothTimer);
}

InputConvertGame::~InputConvertGame()
{
    resetMouseMoveSmoothing();
    if (m_gameMap) {
        emit grabCursor(false);
        hideMouseCursor(false);
    }
}

void InputConvertGame::mouseEvent(const QMouseEvent *from, const QSize &frameSize, const QSize &showSize)
{
    // 处理开关按键
    if (!m_keyMap.isSwitchOnKeyboard() && !m_keyMap.isSwitchOnWheel() && m_keyMap.getSwitchKey() == static_cast<int>(from->button())) {
        if (from->type() != QEvent::MouseButtonPress) {
            return;
        }
        if (!switchGameMap()) {
            m_needBackMouseMove = false;
        }
        return;
    }

    // Handle mouse button configured with switchMap while cursor is temporarily released
    if (m_needBackMouseMove && m_gameMap && (QEvent::MouseButtonPress == from->type() || QEvent::MouseButtonRelease == from->type())) {
        const KeyMap::KeyMapNode &mnode = m_keyMap.getKeyMapNodeMouse(from->button());
        if (KeyMap::KMT_CLICK == mnode.type && mnode.data.click.switchMap) {
            updateSize(frameSize, showSize);
            processMouseClick(from);
            return;
        }
    }

    if (!m_needBackMouseMove && m_gameMap) {
        updateSize(frameSize, showSize);
        // mouse move
        if (m_keyMap.isValidMouseMoveMap()) {
            if (processMouseMove(from)) {
                return;
            }
        }
        // mouse click (supports ALL mouse buttons & all action types)
        if (processMouseClick(from)) {
            return;
        }
        // In FPS keymap mode, never let unmapped mouse clicks fall through as raw center-screen taps
        return;
    }
    InputConvertNormal::mouseEvent(from, frameSize, showSize);
}

void InputConvertGame::wheelEvent(const QWheelEvent *from, const QSize &frameSize, const QSize &showSize)
{
    if (!from) {
        return;
    }

    QPoint delta = from->angleDelta();
    if (delta.isNull()) {
        delta = from->pixelDelta();
    }
    int wheelDir = 0;
    if (std::abs(delta.y()) >= std::abs(delta.x())) {
        if (delta.y() > 0) wheelDir = KeyMap::WHEEL_UP;
        else if (delta.y() < 0) wheelDir = KeyMap::WHEEL_DOWN;
    } else {
        if (delta.x() > 0) wheelDir = KeyMap::WHEEL_RIGHT;
        else if (delta.x() < 0) wheelDir = KeyMap::WHEEL_LEFT;
    }

    if (wheelDir > 0 && m_keyMap.isSwitchOnWheel() && m_keyMap.getSwitchKey() == wheelDir) {
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        if (nowMs - m_lastWheelTriggerMs[wheelDir] >= 180) {
            m_lastWheelTriggerMs[wheelDir] = nowMs;
            if (!switchGameMap()) {
                m_needBackMouseMove = false;
            }
        }
        return;
    }

    if (m_gameMap && !m_needBackMouseMove) {
        updateSize(frameSize, showSize);
        if (wheelDir > 0) {
            const KeyMap::KeyMapNode &node = m_keyMap.getKeyMapNodeWheel(wheelDir);
            if (node.type != KeyMap::KMT_INVALID) {
                const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
                if (nowMs - m_lastWheelTriggerMs[wheelDir] >= 45) {
                    m_lastWheelTriggerMs[wheelDir] = nowMs;
                    dispatchWheelTrigger(node, TOUCH_NS_WHEEL | wheelDir);
                }
            }
        }
    } else {
        InputConvertNormal::wheelEvent(from, frameSize, showSize);
    }
}

void InputConvertGame::keyEvent(const QKeyEvent *from, const QSize &frameSize, const QSize &showSize)
{
    // 处理开关按键
    if (m_keyMap.isSwitchOnKeyboard() && m_keyMap.getSwitchKey() == from->key()) {
        if (QEvent::KeyPress != from->type() || from->isAutoRepeat()) {
            return;
        }
        if (!switchGameMap()) {
            m_needBackMouseMove = false;
        }
        return;
    }

    // Resolve key node with ergonomic fallbacks:
    // 1. Direct exact Qt::Key match
    // 2. Return <-> Numpad Enter fallback if only one is bound
    // 3. On macOS, physical Control (Qt::Key_Meta) falls back to Qt::Key_Control if Key_Meta isn't separately bound
    int resolvedKey = from->key();
    const KeyMap::KeyMapNode *nodePtr = &m_keyMap.getKeyMapNodeKey(resolvedKey);
    if (nodePtr->type == KeyMap::KMT_INVALID) {
        if (resolvedKey == Qt::Key_Enter) {
            const KeyMap::KeyMapNode &alt = m_keyMap.getKeyMapNodeKey(Qt::Key_Return);
            if (alt.type != KeyMap::KMT_INVALID) {
                nodePtr = &alt;
                resolvedKey = Qt::Key_Return;
            }
        } else if (resolvedKey == Qt::Key_Return) {
            const KeyMap::KeyMapNode &alt = m_keyMap.getKeyMapNodeKey(Qt::Key_Enter);
            if (alt.type != KeyMap::KMT_INVALID) {
                nodePtr = &alt;
                resolvedKey = Qt::Key_Enter;
            }
        }
#ifdef Q_OS_MACOS
        else if (resolvedKey == Qt::Key_Meta) {
            const KeyMap::KeyMapNode &alt = m_keyMap.getKeyMapNodeKey(Qt::Key_Control);
            if (alt.type != KeyMap::KMT_INVALID) {
                nodePtr = &alt;
                resolvedKey = Qt::Key_Control;
            }
        }
#endif
    }
    const KeyMap::KeyMapNode &node = *nodePtr;

    // 处理特殊按键：可以释放出鼠标的按键
    if (m_needBackMouseMove && KeyMap::KMT_CLICK == node.type && node.data.click.switchMap) {
        updateSize(frameSize, showSize);
        // Qt::Key_Tab Qt::Key_M for PUBG mobile
        processKeyClick(node.data.click.keyNode.pos, false, node.data.click.switchMap, from);
        return;
    }

    if (m_gameMap) {
        updateSize(frameSize, showSize);
        if (!from || from->isAutoRepeat()) {
            return;
        }

        // small eyes
        if (m_keyMap.isValidMouseMoveMap()
            && (from->key() == m_keyMap.getMouseMoveMap().data.mouseMove.smallEyes.key
                || resolvedKey == m_keyMap.getMouseMoveMap().data.mouseMove.smallEyes.key)) {
            resetMouseMoveSmoothing();
            m_ctrlMouseMove.smallEyes = (QEvent::KeyPress == from->type());

            if (QEvent::KeyPress == from->type()) {
                m_processMouseMove = false;
                int delay = 30;
                QTimer::singleShot(delay, this, [this]() { mouseMoveStopTouch(); });
                QTimer::singleShot(delay * 2, this, [this]() {
                    mouseMoveStartTouch(nullptr);
                    m_processMouseMove = true;
                });

                stopMouseMoveTimer();
            } else {
                mouseMoveStopTouch();
                mouseMoveStartTouch(nullptr);
            }
            return;
        }

        switch (node.type) {
        // 处理方向盘
        case KeyMap::KMT_STEER_WHEEL:
            processSteerWheel(node, from);
            return;
        // 处理普通按键
        case KeyMap::KMT_CLICK:
            processKeyClick(node.data.click.keyNode.pos, false, node.data.click.switchMap, from);
            processAndroidKey(node.data.click.keyNode.androidKey, from);
            return;
        case KeyMap::KMT_CLICK_TWICE:
            processKeyClick(node.data.clickTwice.keyNode.pos, true, false, from);
            processAndroidKey(node.data.clickTwice.keyNode.androidKey, from);
            return;
        case KeyMap::KMT_CLICK_MULTI:
            processKeyClickMulti(node.data.clickMulti.keyNode.delayClickNodes, node.data.clickMulti.keyNode.delayClickNodesCount, from);
            return;
        case KeyMap::KMT_DRAG:
            processKeyDrag(node.data.drag.keyNode.pos, node.data.drag.keyNode.extendPos,
                         node.data.drag.startDelay, node.data.drag.dragSpeed, from);
            return;
        case KeyMap::KMT_ANDROID_KEY:
            processAndroidKey(node.data.androidKey.keyNode.androidKey, from);
        default:
            break;
        }
    } else {
        InputConvertNormal::keyEvent(from, frameSize, showSize);
    }
}

bool InputConvertGame::isCurrentCustomKeymap()
{
    return m_gameMap;
}

void InputConvertGame::injectRecoilDelta(double pixelDx, double pixelDy, const QSize &frameSize, const QSize &showSize)
{
    if (!m_gameMap || m_needBackMouseMove || !m_keyMap.isValidMouseMoveMap() || !m_processMouseMove) {
        return;
    }
    if (frameSize.isValid() && showSize.isValid()) {
        updateSize(frameSize, showSize);
    }
    if (m_showSize.width() <= 0 || m_showSize.height() <= 0) {
        return;
    }
    if (std::fabs(pixelDx) < 1e-6 && std::fabs(pixelDy) < 1e-6) {
        return;
    }

    const QPointF speedRatio = m_keyMap.getMouseMoveMap().data.mouseMove.speedRatio;
    const double sx = qMax(0.05, speedRatio.x());
    const double sy = qMax(0.05, speedRatio.y());
    const double normDx = (pixelDx / sx) / m_showSize.width();
    const double normDy = (pixelDy / sy) / m_showSize.height();

    m_ctrlMouseMove.pendingDelta.rx() = qBound(-0.45, m_ctrlMouseMove.pendingDelta.x() + normDx, 0.45);
    m_ctrlMouseMove.pendingDelta.ry() = qBound(-0.45, m_ctrlMouseMove.pendingDelta.y() + normDy, 0.45);
    startMouseMoveTimer();

    if (m_ctrlMouseMove.reanchoring) {
        return;
    }

    const bool catchingUp = (m_ctrlMouseMove.smoothTimer && m_ctrlMouseMove.smoothTimer->isActive());
    stepMouseMoveSmoothing(catchingUp ? 0.75 : 1.0);
    if (!m_ctrlMouseMove.pendingDelta.isNull() && !m_ctrlMouseMove.reanchoring
        && m_ctrlMouseMove.smoothTimer && !m_ctrlMouseMove.smoothTimer->isActive()) {
        m_ctrlMouseMove.smoothTimer->start();
    }
}

void InputConvertGame::loadKeyMap(const QString &json)
{
    m_keyMap.loadKeyMap(json);
}

void InputConvertGame::updateSize(const QSize &frameSize, const QSize &showSize)
{
    if (showSize != m_showSize) {
        if (m_gameMap && !m_needBackMouseMove && m_keyMap.isValidMouseMoveMap()) {
            // show size change, resize grab cursor
            emit grabCursor(true);
        }
    }
    m_frameSize = frameSize;
    m_showSize = showSize;
}

void InputConvertGame::sendTouchDownEvent(int id, QPointF pos)
{
    sendTouchEvent(id, pos, AMOTION_EVENT_ACTION_DOWN);
}

void InputConvertGame::sendTouchMoveEvent(int id, QPointF pos)
{
    sendTouchEvent(id, pos, AMOTION_EVENT_ACTION_MOVE);
}

void InputConvertGame::sendTouchUpEvent(int id, QPointF pos)
{
    sendTouchEvent(id, pos, AMOTION_EVENT_ACTION_UP);
}

void InputConvertGame::sendTouchEvent(int id, QPointF pos, AndroidMotioneventAction action)
{
    if (0 > id || MULTI_TOUCH_MAX_NUM - 1 < id) {
        Q_ASSERT(0);
        return;
    }
    //qDebug() << "id:" << id << " pos:" << pos << " action" << action;
    ControlMsg *controlMsg = new ControlMsg(ControlMsg::CMT_INJECT_TOUCH);
    if (!controlMsg) {
        return;
    }

    QPoint absolutePos = calcFrameAbsolutePos(pos).toPoint();
    if (AMOTION_EVENT_ACTION_MOVE == action && m_lastTouchPos[id] == absolutePos) {
        delete controlMsg;
        return;
    }
    if (AMOTION_EVENT_ACTION_UP == action) {
        m_lastTouchPos[id] = QPoint(-1, -1);
    } else {
        m_lastTouchPos[id] = absolutePos;
    }

    controlMsg->setInjectTouchMsgData(
        static_cast<quint64>(id),
        action,
        static_cast<AndroidMotioneventButtons>(0),
        static_cast<AndroidMotioneventButtons>(0),
        QRect(absolutePos, m_frameSize),
        AMOTION_EVENT_ACTION_UP == action ? 0.0f : 1.0f);
    sendControlMsg(controlMsg);
}

void InputConvertGame::sendKeyEvent(AndroidKeyeventAction action, AndroidKeycode keyCode) {
    ControlMsg *controlMsg = new ControlMsg(ControlMsg::CMT_INJECT_KEYCODE);
    if (!controlMsg) {
        return;
    }

    controlMsg->setInjectKeycodeMsgData(action, keyCode, 0, AMETA_NONE);
    sendControlMsg(controlMsg);
}

QPointF InputConvertGame::calcFrameAbsolutePos(QPointF relativePos)
{
    QPointF absolutePos;
    absolutePos.setX(m_frameSize.width() * relativePos.x());
    absolutePos.setY(m_frameSize.height() * relativePos.y());
    return absolutePos;
}

QPointF InputConvertGame::calcScreenAbsolutePos(QPointF relativePos)
{
    QPointF absolutePos;
    absolutePos.setX(m_showSize.width() * relativePos.x());
    absolutePos.setY(m_showSize.height() * relativePos.y());
    return absolutePos;
}

int InputConvertGame::attachTouchID(int key)
{
    for (int i = 0; i < MULTI_TOUCH_MAX_NUM; i++) {
        if (0 == m_multiTouchID[i]) {
            m_multiTouchID[i] = key;
            return i;
        }
    }
    return -1;
}

void InputConvertGame::detachTouchID(int key)
{
    for (int i = 0; i < MULTI_TOUCH_MAX_NUM; i++) {
        if (key == m_multiTouchID[i]) {
            m_multiTouchID[i] = 0;
            return;
        }
    }
}

int InputConvertGame::getTouchID(int key)
{
    for (int i = 0; i < MULTI_TOUCH_MAX_NUM; i++) {
        if (key == m_multiTouchID[i]) {
            return i;
        }
    }
    return -1;
}

// -------- steer wheel event --------

void InputConvertGame::getDelayQueue(const QPointF& start, const QPointF& end,
                                     const double& distanceStep, const double& posStepconst,
                                     quint32 lowestTimer, quint32 highestTimer,
                                     QQueue<QPointF>& queuePos, QQueue<quint32>& queueTimer) {
    const double dx = end.x() - start.x();
    const double dy = end.y() - start.y();
    const double maxDelta = (std::fabs(dx) > std::fabs(dy)) ? std::fabs(dx) : std::fabs(dy);
    const double safeStep = (distanceStep > 1e-6) ? distanceStep : 0.01;
    const int steps = qMax(1, static_cast<int>(std::ceil(maxDelta / safeStep)));
    const double stepX = dx / steps;
    const double stepY = dy / steps;

    QQueue<QPointF> queue;
    QQueue<quint32> queue2;
    double x1 = start.x();
    double y1 = start.y();
    for (int i = 1; i <= steps; ++i) {
        x1 += stepX;
        y1 += stepY;
        if (i == steps) {
            // Always land on exact target coordinate (fixes WASD crooked walk after releasing A/D)
            queue.enqueue(end);
        } else {
            QPointF pos(
                x1 + (QRandomGenerator::global()->bounded(posStepconst * 2) - posStepconst),
                y1 + (QRandomGenerator::global()->bounded(posStepconst * 2) - posStepconst));
            queue.enqueue(pos);
        }
        queue2.enqueue(QRandomGenerator::global()->bounded(lowestTimer, qMax(lowestTimer + 1, highestTimer)));
    }

    queuePos = queue;
    queueTimer = queue2;
}

void InputConvertGame::onSteerWheelTimer() {
    if(m_ctrlSteerWheel.delayData.queuePos.empty()) {
        return;
    }
    int id = getTouchID(m_ctrlSteerWheel.touchKey);
    m_ctrlSteerWheel.delayData.currentPos = m_ctrlSteerWheel.delayData.queuePos.dequeue();
    sendTouchMoveEvent(id, m_ctrlSteerWheel.delayData.currentPos);

    if(m_ctrlSteerWheel.delayData.queuePos.empty() && m_ctrlSteerWheel.delayData.pressedNum == 0) {
        sendTouchUpEvent(id, m_ctrlSteerWheel.delayData.currentPos);
        detachTouchID(m_ctrlSteerWheel.touchKey);
        return;
    }

    if(!m_ctrlSteerWheel.delayData.queuePos.empty()) {
        m_ctrlSteerWheel.delayData.timer->start(m_ctrlSteerWheel.delayData.queueTimer.dequeue());
    }
}

void InputConvertGame::processSteerWheel(const KeyMap::KeyMapNode &node, const QKeyEvent *from)
{
    int key = from->key();
    bool flag = from->type() == QEvent::KeyPress;
    // identify keys
    if (key == node.data.steerWheel.up.key) {
        m_ctrlSteerWheel.pressedUp = flag;
    } else if (key == node.data.steerWheel.right.key) {
        m_ctrlSteerWheel.pressedRight = flag;
    } else if (key == node.data.steerWheel.down.key) {
        m_ctrlSteerWheel.pressedDown = flag;
    } else { // left
        m_ctrlSteerWheel.pressedLeft = flag;
    }

    // calc offset and pressed number
    QPointF offset(0.0, 0.0);
    int pressedNum = 0;
    if (m_ctrlSteerWheel.pressedUp) {
        ++pressedNum;
        offset.ry() -= node.data.steerWheel.up.extendOffset;
    }
    if (m_ctrlSteerWheel.pressedRight) {
        ++pressedNum;
        offset.rx() += node.data.steerWheel.right.extendOffset;
    }
    if (m_ctrlSteerWheel.pressedDown) {
        ++pressedNum;
        offset.ry() += node.data.steerWheel.down.extendOffset;
    }
    if (m_ctrlSteerWheel.pressedLeft) {
        ++pressedNum;
        offset.rx() -= node.data.steerWheel.left.extendOffset;
    }
    m_ctrlSteerWheel.delayData.pressedNum = pressedNum;

    // last key release and timer no active, active timer to detouch
    if (pressedNum == 0) {
        if (m_ctrlSteerWheel.delayData.timer->isActive()) {
            m_ctrlSteerWheel.delayData.timer->stop();
            m_ctrlSteerWheel.delayData.queueTimer.clear();
            m_ctrlSteerWheel.delayData.queuePos.clear();
        }

        sendTouchUpEvent(getTouchID(m_ctrlSteerWheel.touchKey), m_ctrlSteerWheel.delayData.currentPos);
        detachTouchID(m_ctrlSteerWheel.touchKey);
        return;
    }

    // process steer wheel key event
    m_ctrlSteerWheel.delayData.timer->stop();
    m_ctrlSteerWheel.delayData.queueTimer.clear();
    m_ctrlSteerWheel.delayData.queuePos.clear();

    // first press, get key and touch down
    const QPointF targetPos = node.data.steerWheel.centerPos + offset;
    if (pressedNum == 1 && flag) {
        m_ctrlSteerWheel.touchKey = from->key();
        int id = attachTouchID(m_ctrlSteerWheel.touchKey);
        m_ctrlSteerWheel.delayData.currentPos = node.data.steerWheel.centerPos;
        sendTouchDownEvent(id, node.data.steerWheel.centerPos);

        // Immediate 0ms midpoint + 2ms exact lock-on (zero random jitter, 0-drift straight WASD)
        const QPointF midPos = node.data.steerWheel.centerPos + offset * 0.5;
        m_ctrlSteerWheel.delayData.currentPos = midPos;
        sendTouchMoveEvent(id, midPos);

        m_ctrlSteerWheel.delayData.queuePos.enqueue(targetPos);
        m_ctrlSteerWheel.delayData.queueTimer.enqueue(2);
        m_ctrlSteerWheel.delayData.timer->start(2);
    } else {
        // Finger already active on joystick: 0.00ms instant synchronous direction switch
        int id = getTouchID(m_ctrlSteerWheel.touchKey);
        if (id >= 0) {
            const QPointF midPos = (m_ctrlSteerWheel.delayData.currentPos + targetPos) * 0.5;
            sendTouchMoveEvent(id, midPos);
            m_ctrlSteerWheel.delayData.currentPos = targetPos;
            sendTouchMoveEvent(id, targetPos);
        }
    }
    return;
}

// -------- key event --------

void InputConvertGame::processKeyClick(const QPointF &clickPos, bool clickTwice, bool switchMap, const QKeyEvent *from)
{
    if (switchMap && QEvent::KeyRelease == from->type()) {
        m_needBackMouseMove = !m_needBackMouseMove;
        resetMouseMoveSmoothing();
        if (m_needBackMouseMove) {
            stopMouseMoveTimer();
            mouseMoveStopTouch();
        }
        hideMouseCursor(!m_needBackMouseMove);
        emit grabCursor(!m_needBackMouseMove);
    }

    if (QEvent::KeyPress == from->type()) {
        int id = attachTouchID(from->key());
        sendTouchDownEvent(id, clickPos);
        if (clickTwice) {
            sendTouchUpEvent(getTouchID(from->key()), clickPos);
            detachTouchID(from->key());
        }
    } else if (QEvent::KeyRelease == from->type()) {
        if (clickTwice) {
            int id = attachTouchID(from->key());
            sendTouchDownEvent(id, clickPos);
        }
        sendTouchUpEvent(getTouchID(from->key()), clickPos);
        detachTouchID(from->key());
    }
}

void InputConvertGame::processKeyClickMulti(const KeyMap::DelayClickNode *nodes, const int count, const QKeyEvent *from)
{
    if (QEvent::KeyPress != from->type()) {
        return;
    }

    int key = from->key();
    int delay = 0;
    QPointF clickPos;

    for (int i = 0; i < count; i++) {
        delay += nodes[i].delay;
        clickPos = nodes[i].pos;
        QTimer::singleShot(delay, this, [this, key, clickPos]() {
            int id = attachTouchID(key);
            sendTouchDownEvent(id, clickPos);
        });

        // Don't up it too fast
        delay += 20;
        QTimer::singleShot(delay, this, [this, key, clickPos]() {
            int id = getTouchID(key);
            sendTouchUpEvent(id, clickPos);
            detachTouchID(key);
        });
    }
}

void InputConvertGame::onDragTimer() {
    if(m_dragDelayData.queuePos.empty()) {
        return;
    }
    int id = getTouchID(m_dragDelayData.pressKey);
    m_dragDelayData.currentPos = m_dragDelayData.queuePos.dequeue();
    sendTouchMoveEvent(id, m_dragDelayData.currentPos);

    if(m_dragDelayData.queuePos.empty()) {
        delete m_dragDelayData.timer;
        m_dragDelayData.timer = nullptr;

        sendTouchUpEvent(id, m_dragDelayData.currentPos);
        detachTouchID(m_dragDelayData.pressKey);

        m_dragDelayData.currentPos = QPointF();
        m_dragDelayData.pressKey = 0;
        return;
    }

    if(!m_dragDelayData.queuePos.empty()) {
        m_dragDelayData.timer->start(m_dragDelayData.queueTimer.dequeue());
    }
}

void InputConvertGame::processKeyDrag(const QPointF &startPos, QPointF endPos, quint32 startDelay, float dragSpeed, const QKeyEvent *from)
{
    if (QEvent::KeyPress == from->type()) {
        // stop last
        if (m_dragDelayData.timer && m_dragDelayData.timer->isActive()) {
            m_dragDelayData.timer->stop();
            delete m_dragDelayData.timer;
            m_dragDelayData.timer = nullptr;
            m_dragDelayData.queuePos.clear();
            m_dragDelayData.queueTimer.clear();

            sendTouchUpEvent(getTouchID(m_dragDelayData.pressKey), m_dragDelayData.currentPos);
            detachTouchID(m_dragDelayData.pressKey);

            m_dragDelayData.currentPos = QPointF();
            m_dragDelayData.pressKey = 0;
        }

        // start this
        int id = attachTouchID(from->key());
        sendTouchDownEvent(id, startPos);

        m_dragDelayData.timer = new QTimer(this);
        m_dragDelayData.timer->setSingleShot(true);
        connect(m_dragDelayData.timer, &QTimer::timeout, this, &InputConvertGame::onDragTimer);
        m_dragDelayData.pressKey = from->key();
        m_dragDelayData.currentPos = startPos;
        m_dragDelayData.queuePos.clear();
        m_dragDelayData.queueTimer.clear();

        // Clamp dragSpeed to 0-1 range
        const float speed = qBound(0.0f, static_cast<float>(dragSpeed), 1.0f);
        
        // Calculate delays based on dragSpeed
        // dragSpeed = 1 -> minDelay = 1, maxDelay = 2 (fastest)
        // dragSpeed = 0 -> minDelay = 30, maxDelay = 40 (slowest)
        const quint32 minDelay = static_cast<quint32>(1 + (1.0f - speed) * 29);  // 1 to 30
        const quint32 maxDelay = minDelay + static_cast<quint32>((1.0f - speed) * 9) + 1;  // // min + (0 to 9) + 1

        getDelayQueue(startPos, endPos,
                      0.01f, 0.0005f,
                      minDelay,
                      maxDelay,
                      m_dragDelayData.queuePos,
                      m_dragDelayData.queueTimer);

        m_dragDelayData.timer->start(startDelay);
    }
}

void InputConvertGame::processAndroidKey(AndroidKeycode androidKey, const QKeyEvent *from)
{
    if (AKEYCODE_UNKNOWN == androidKey) {
        return;
    }

    AndroidKeyeventAction action;
    switch (from->type()) {
    case QEvent::KeyPress:
        action = AKEY_EVENT_ACTION_DOWN;
        break;
    case QEvent::KeyRelease:
        action = AKEY_EVENT_ACTION_UP;
        break;
    default:
        return;
    }

    sendKeyEvent(action, androidKey);
}

// -------- mouse & wheel event --------

void InputConvertGame::dispatchButtonAction(const KeyMap::KeyMapNode &node, int touchKey, bool isPress)
{
    switch (node.type) {
    case KeyMap::KMT_CLICK: {
        if (node.data.click.switchMap && !isPress) {
            m_needBackMouseMove = !m_needBackMouseMove;
            resetMouseMoveSmoothing();
            if (m_needBackMouseMove) {
                stopMouseMoveTimer();
                mouseMoveStopTouch();
            }
            hideMouseCursor(!m_needBackMouseMove);
            emit grabCursor(!m_needBackMouseMove);
        }
        if (isPress) {
            int id = getTouchID(touchKey);
            if (id < 0) id = attachTouchID(touchKey);
            if (id >= 0) sendTouchDownEvent(id, node.data.click.keyNode.pos);
        } else {
            int id = getTouchID(touchKey);
            if (id >= 0) {
                sendTouchUpEvent(id, node.data.click.keyNode.pos);
                detachTouchID(touchKey);
            }
        }
        if (node.data.click.keyNode.androidKey != AKEYCODE_UNKNOWN) {
            sendKeyEvent(isPress ? AKEY_EVENT_ACTION_DOWN : AKEY_EVENT_ACTION_UP,
                         node.data.click.keyNode.androidKey);
        }
    } break;

    case KeyMap::KMT_CLICK_TWICE: {
        const QPointF pos = node.data.clickTwice.keyNode.pos;
        if (isPress) {
            int id = attachTouchID(touchKey);
            if (id >= 0) {
                sendTouchDownEvent(id, pos);
                sendTouchUpEvent(id, pos);
                detachTouchID(touchKey);
            }
        } else {
            int id = attachTouchID(touchKey);
            if (id >= 0) {
                sendTouchDownEvent(id, pos);
                sendTouchUpEvent(id, pos);
                detachTouchID(touchKey);
            }
        }
        if (node.data.clickTwice.keyNode.androidKey != AKEYCODE_UNKNOWN) {
            sendKeyEvent(isPress ? AKEY_EVENT_ACTION_DOWN : AKEY_EVENT_ACTION_UP,
                         node.data.clickTwice.keyNode.androidKey);
        }
    } break;

    case KeyMap::KMT_CLICK_MULTI: {
        if (!isPress) break;
        const KeyMap::DelayClickNode *nodes = node.data.clickMulti.keyNode.delayClickNodes;
        const int count = node.data.clickMulti.keyNode.delayClickNodesCount;
        int delay = 0;
        for (int i = 0; i < count; ++i) {
            delay += nodes[i].delay;
            const QPointF clickPos = nodes[i].pos;
            QTimer::singleShot(delay, this, [this, touchKey, clickPos]() {
                int id = attachTouchID(touchKey);
                if (id >= 0) sendTouchDownEvent(id, clickPos);
            });
            delay += 20;
            QTimer::singleShot(delay, this, [this, touchKey, clickPos]() {
                int id = getTouchID(touchKey);
                if (id >= 0) {
                    sendTouchUpEvent(id, clickPos);
                    detachTouchID(touchKey);
                }
            });
        }
    } break;

    case KeyMap::KMT_DRAG: {
        if (!isPress) break;
        QKeyEvent synthKey(QEvent::KeyPress, touchKey, Qt::NoModifier);
        processKeyDrag(node.data.drag.keyNode.pos, node.data.drag.keyNode.extendPos,
                       node.data.drag.startDelay, node.data.drag.dragSpeed, &synthKey);
    } break;

    case KeyMap::KMT_ANDROID_KEY: {
        if (node.data.androidKey.keyNode.androidKey != AKEYCODE_UNKNOWN) {
            sendKeyEvent(isPress ? AKEY_EVENT_ACTION_DOWN : AKEY_EVENT_ACTION_UP,
                         node.data.androidKey.keyNode.androidKey);
        }
    } break;

    default:
        break;
    }
}

void InputConvertGame::dispatchWheelTrigger(const KeyMap::KeyMapNode &node, int touchKey)
{
    if (node.type == KeyMap::KMT_CLICK) {
        const QPointF pos = node.data.click.keyNode.pos;
        const AndroidKeycode akey = node.data.click.keyNode.androidKey;
        int id = getTouchID(touchKey);
        if (id < 0) id = attachTouchID(touchKey);
        if (id >= 0) {
            sendTouchDownEvent(id, pos);
            QTimer::singleShot(30, this, [this, touchKey, pos]() {
                int relId = getTouchID(touchKey);
                if (relId >= 0) {
                    sendTouchUpEvent(relId, pos);
                    detachTouchID(touchKey);
                }
            });
        }
        if (akey != AKEYCODE_UNKNOWN) {
            sendKeyEvent(AKEY_EVENT_ACTION_DOWN, akey);
            QTimer::singleShot(30, this, [this, akey]() {
                sendKeyEvent(AKEY_EVENT_ACTION_UP, akey);
            });
        }
        if (node.data.click.switchMap) {
            m_needBackMouseMove = !m_needBackMouseMove;
            resetMouseMoveSmoothing();
            if (m_needBackMouseMove) {
                stopMouseMoveTimer();
                mouseMoveStopTouch();
            }
            hideMouseCursor(!m_needBackMouseMove);
            emit grabCursor(!m_needBackMouseMove);
        }
        return;
    }
    if (node.type == KeyMap::KMT_CLICK_TWICE) {
        const QPointF pos = node.data.clickTwice.keyNode.pos;
        dispatchButtonAction(node, touchKey, true);
        QTimer::singleShot(45, this, [this, touchKey, pos]() {
            int id = attachTouchID(touchKey);
            if (id >= 0) {
                sendTouchDownEvent(id, pos);
                sendTouchUpEvent(id, pos);
                detachTouchID(touchKey);
            }
        });
        return;
    }
    if (node.type == KeyMap::KMT_ANDROID_KEY) {
        const AndroidKeycode akey = node.data.androidKey.keyNode.androidKey;
        if (akey != AKEYCODE_UNKNOWN) {
            sendKeyEvent(AKEY_EVENT_ACTION_DOWN, akey);
            QTimer::singleShot(30, this, [this, akey]() {
                sendKeyEvent(AKEY_EVENT_ACTION_UP, akey);
            });
        }
        return;
    }
    dispatchButtonAction(node, touchKey, true);
}

bool InputConvertGame::processMouseClick(const QMouseEvent *from)
{
    const KeyMap::KeyMapNode &node = m_keyMap.getKeyMapNodeMouse(from->button());
    if (KeyMap::KMT_INVALID == node.type) {
        return false;
    }

    const int touchKey = TOUCH_NS_MOUSE | static_cast<int>(from->button());
    if (QEvent::MouseButtonPress == from->type() || QEvent::MouseButtonDblClick == from->type()) {
        dispatchButtonAction(node, touchKey, true);
        return true;
    }
    if (QEvent::MouseButtonRelease == from->type()) {
        dispatchButtonAction(node, touchKey, false);
        return true;
    }
    return false;
}

bool InputConvertGame::processMouseMove(const QMouseEvent *from)
{
    if (QEvent::MouseMove != from->type()) {
        return false;
    }

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    const QPointF curPos = from->localPos();
    const QPointF globPos = from->globalPos();
#else
    const QPointF curPos = from->position();
    const QPointF globPos = from->globalPosition();
#endif

    // Native macOS raw relative mouse delta (from CocoaMouseTap NSEvent deltaX/deltaY with cursor frozen at center)
    const bool isRawRelativeDelta = (globPos.x() < -90000.0 && globPos.y() < -90000.0);

#ifdef Q_OS_MACOS
    if (!isRawRelativeDelta) {
        // Ignore regular Qt MouseMove while cursor is frozen at center by CGAssociateMouseAndMouseCursorPosition(false)
        return true;
    }
#endif

    QPointF distance_raw(0.0, 0.0);
    bool hasDelta = false;
    if (isRawRelativeDelta) {
        distance_raw = curPos;
        hasDelta = (!distance_raw.isNull());
    } else {
        const QPointF lastPos = m_ctrlMouseMove.lastPos;
        m_ctrlMouseMove.lastPos = curPos;
        if (m_ctrlMouseMove.ignoreCount > 0) {
            --m_ctrlMouseMove.ignoreCount;
            checkCursorPos(from);
            return true;
        }
        if (!lastPos.isNull()) {
            distance_raw = curPos - lastPos;
            hasDelta = (std::fabs(distance_raw.x()) <= m_showSize.width() * 0.35
                        && std::fabs(distance_raw.y()) <= m_showSize.height() * 0.35);
        }
    }

    if (hasDelta && m_processMouseMove && m_showSize.width() > 0 && m_showSize.height() > 0) {
        const QPointF speedRatio{m_keyMap.getMouseMoveMap().data.mouseMove.speedRatio};
        const QPointF distance{distance_raw.x() / speedRatio.x(), distance_raw.y() / speedRatio.y()};
        const double normDx = distance.x() / m_showSize.width();
        const double normDy = distance.y() / m_showSize.height();

        if (normDx < -0.00005) {
            m_ctrlMouseMove.lastSwipeDirX = -1;
        } else if (normDx > 0.00005) {
            m_ctrlMouseMove.lastSwipeDirX = 1;
        }

        m_ctrlMouseMove.pendingDelta.rx() = qBound(-0.45, m_ctrlMouseMove.pendingDelta.x() + normDx, 0.45);
        m_ctrlMouseMove.pendingDelta.ry() = qBound(-0.45, m_ctrlMouseMove.pendingDelta.y() + normDy, 0.45);
        startMouseMoveTimer();

        if (m_ctrlMouseMove.reanchoring) {
            return true;
        }

        // True 0-latency 1:1 realtime pass-through (100% immediate dispatch);
        // only blend at 500Hz during brief 2-4ms post-reanchor catch-up.
        const bool catchingUp = (m_ctrlMouseMove.smoothTimer && m_ctrlMouseMove.smoothTimer->isActive());
        stepMouseMoveSmoothing(catchingUp ? 0.75 : 1.0);
        if (!m_ctrlMouseMove.pendingDelta.isNull() && !m_ctrlMouseMove.reanchoring
            && m_ctrlMouseMove.smoothTimer && !m_ctrlMouseMove.smoothTimer->isActive()) {
            m_ctrlMouseMove.smoothTimer->start();
        }
    }

    if (!isRawRelativeDelta && checkCursorPos(from)) {
        m_ctrlMouseMove.lastPos = QPointF(0.0, 0.0);
    }

    return true;
}

bool InputConvertGame::checkCursorPos(const QMouseEvent *from)
{
    if (m_showSize.width() <= 0 || m_showSize.height() <= 0) {
        return false;
    }
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    const QPoint pos = from->pos();
#else
    const QPoint pos = from->position().toPoint();
#endif
    const QPoint center(m_showSize.width() / 2, m_showSize.height() / 2);
    const int limitX = qMax(40, m_showSize.width() / 4);
    const int limitY = qMax(40, m_showSize.height() / 4);

    if (std::abs(pos.x() - center.x()) > limitX || std::abs(pos.y() - center.y()) > limitY
        || pos.x() < CURSOR_POS_CHECK || pos.x() > m_showSize.width() - CURSOR_POS_CHECK
        || pos.y() < CURSOR_POS_CHECK || pos.y() > m_showSize.height() - CURSOR_POS_CHECK) {
        moveCursorTo(from, center);
        return true;
    }
    return false;
}

void InputConvertGame::moveCursorTo(const QMouseEvent *from, const QPoint &localPosPixel)
{
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    QPoint posOffset = from->pos() - localPosPixel;
    QPoint globalPos = from->globalPos();
#else
    QPoint posOffset = from->position().toPoint() - localPosPixel;
    QPoint globalPos = from->globalPosition().toPoint();
#endif
    globalPos -= posOffset;
    //qDebug()<<"move cursor to "<<globalPos<<" offset "<<posOffset;
#ifdef Q_OS_MACOS
    // On macOS, QCursor::setPos() posts a synthetic mouse-moved event (CGEventPost)
    // and does NOT re-associate the hardware mouse with the on-screen cursor, so the
    // warp does not "stick": the next hardware delta snaps the cursor back. That makes
    // mouseMoveMap re-centering a no-op, and the camera can no longer pan past the edge.
    // CGWarpMouseCursorPosition performs a real warp, and
    // CGAssociateMouseAndMouseCursorPosition(true) immediately restores the
    // mouse<->cursor association so subsequent hardware deltas keep flowing. This
    // mirrors the approach already used in util/mousetap/cocoamousetap.mm.
    CGWarpMouseCursorPosition(CGPointMake(globalPos.x(), globalPos.y()));
    CGAssociateMouseAndMouseCursorPosition(true);
#else
    QCursor::setPos(globalPos);
#endif
}

void InputConvertGame::resetMouseMoveSmoothing()
{
    if (m_ctrlMouseMove.reanchorTimer) {
        m_ctrlMouseMove.reanchorTimer->stop();
    }
    if (m_ctrlMouseMove.smoothTimer) {
        m_ctrlMouseMove.smoothTimer->stop();
    }
    m_ctrlMouseMove.reanchoring = false;
    m_ctrlMouseMove.pendingDelta = QPointF(0.0, 0.0);
    m_ctrlMouseMove.lastSwipeDirX = 0;
}

void InputConvertGame::mouseMoveStartTouchAt(const QPointF &startPos)
{
    if (!m_ctrlMouseMove.touching) {
        int id = getTouchID(TOUCH_KEY_CAMERA);
        if (id < 0) {
            id = attachTouchID(TOUCH_KEY_CAMERA);
        }
        if (id >= 0) {
            sendTouchDownEvent(id, startPos);
            m_ctrlMouseMove.lastConverPos = startPos;
            m_ctrlMouseMove.touching = true;
        }
    }
}

void InputConvertGame::mouseMoveStartTouch(const QMouseEvent *from)
{
    Q_UNUSED(from)
    QPointF mouseMoveStartPos = m_ctrlMouseMove.smallEyes
        ? m_keyMap.getMouseMoveMap().data.mouseMove.smallEyes.pos
        : m_keyMap.getMouseMoveMap().data.mouseMove.startPos;
    mouseMoveStartTouchAt(mouseMoveStartPos);
}

void InputConvertGame::mouseMoveStopTouch()
{
    if (m_ctrlMouseMove.touching) {
        int id = getTouchID(TOUCH_KEY_CAMERA);
        if (id >= 0) {
            sendTouchUpEvent(id, m_ctrlMouseMove.lastConverPos);
        }
        detachTouchID(TOUCH_KEY_CAMERA);
        m_ctrlMouseMove.touching = false;
    }
}

void InputConvertGame::onMouseMoveSmoothTimer()
{
    if (!m_gameMap || m_needBackMouseMove || !m_processMouseMove || m_ctrlMouseMove.reanchoring) {
        if (m_ctrlMouseMove.smoothTimer) {
            m_ctrlMouseMove.smoothTimer->stop();
        }
        return;
    }
    if (m_ctrlMouseMove.pendingDelta.isNull()) {
        if (m_ctrlMouseMove.smoothTimer) {
            m_ctrlMouseMove.smoothTimer->stop();
        }
        return;
    }
    stepMouseMoveSmoothing(0.58);
    if (m_ctrlMouseMove.pendingDelta.isNull() || m_ctrlMouseMove.reanchoring) {
        if (m_ctrlMouseMove.smoothTimer) {
            m_ctrlMouseMove.smoothTimer->stop();
        }
    }
}

void InputConvertGame::stepMouseMoveSmoothing(double immediateFraction)
{
    if (m_ctrlMouseMove.pendingDelta.isNull() || m_ctrlMouseMove.reanchoring || !m_processMouseMove) {
        return;
    }

    QPointF step;
    if (immediateFraction >= 0.999) {
        step = m_ctrlMouseMove.pendingDelta;
        m_ctrlMouseMove.pendingDelta = QPointF(0.0, 0.0);
    } else {
        const double remLen = std::hypot(m_ctrlMouseMove.pendingDelta.x(), m_ctrlMouseMove.pendingDelta.y());
        if (remLen < 0.00025) {
            step = m_ctrlMouseMove.pendingDelta;
            m_ctrlMouseMove.pendingDelta = QPointF(0.0, 0.0);
        } else {
            step = m_ctrlMouseMove.pendingDelta * immediateFraction;
            const double maxStep = 0.085;
            const double stepLen = std::hypot(step.x(), step.y());
            if (stepLen > maxStep) {
                step *= (maxStep / stepLen);
            }
            m_ctrlMouseMove.pendingDelta -= step;
            if (std::fabs(m_ctrlMouseMove.pendingDelta.x()) < 1e-6 && std::fabs(m_ctrlMouseMove.pendingDelta.y()) < 1e-6) {
                m_ctrlMouseMove.pendingDelta = QPointF(0.0, 0.0);
            }
        }
    }

    mouseMoveStartTouch(nullptr);
    int id = getTouchID(TOUCH_KEY_CAMERA);
    if (id < 0) {
        return;
    }

    const QPointF baseAnchor = m_ctrlMouseMove.smallEyes
        ? m_keyMap.getMouseMoveMap().data.mouseMove.smallEyes.pos
        : m_keyMap.getMouseMoveMap().data.mouseMove.startPos;
    const double minX = qBound(0.04, qMin(0.06, baseAnchor.x() - 0.05), 0.25);
    const double maxX = qBound(0.75, qMax(0.95, baseAnchor.x() + 0.05), 0.96);
    const double minY = qBound(0.04, qMin(0.06, baseAnchor.y() - 0.05), 0.25);
    const double maxY = qBound(0.75, qMax(0.92, baseAnchor.y() + 0.05), 0.95);

    const QPointF cur = m_ctrlMouseMove.lastConverPos;
    const QPointF rawNext = cur + step;

    if (rawNext.x() >= minX && rawNext.x() <= maxX && rawNext.y() >= minY && rawNext.y() <= maxY) {
        m_ctrlMouseMove.lastConverPos = rawNext;
        sendTouchMoveEvent(id, m_ctrlMouseMove.lastConverPos);
        return;
    }

    // Consume movement right up to the boundary edge before lifting
    const QPointF clampedEdge(qBound(minX, rawNext.x(), maxX),
                              qBound(minY, rawNext.y(), maxY));
    const QPointF consumed = clampedEdge - cur;
    const QPointF unconsumed = step - consumed;
    if (!consumed.isNull()) {
        m_ctrlMouseMove.lastConverPos = clampedEdge;
        sendTouchMoveEvent(id, m_ctrlMouseMove.lastConverPos);
    }
    m_ctrlMouseMove.pendingDelta.rx() = qBound(-0.45, m_ctrlMouseMove.pendingDelta.x() + unconsumed.x(), 0.45);
    m_ctrlMouseMove.pendingDelta.ry() = qBound(-0.45, m_ctrlMouseMove.pendingDelta.y() + unconsumed.y(), 0.45);

    if (m_ctrlMouseMove.smallEyes) {
        m_processMouseMove = false;
        if (m_ctrlMouseMove.smoothTimer) {
            m_ctrlMouseMove.smoothTimer->stop();
        }
        int delay = 20;
        QTimer::singleShot(delay, this, [this]() { mouseMoveStopTouch(); });
        QTimer::singleShot(delay * 2, this, [this]() {
            mouseMoveStartTouch(nullptr);
            m_processMouseMove = true;
        });
    } else {
        if (m_ctrlMouseMove.smoothTimer) {
            m_ctrlMouseMove.smoothTimer->stop();
        }
        mouseMoveStopTouch();
        m_ctrlMouseMove.reanchoring = true;
        if (m_ctrlMouseMove.reanchorTimer) {
            m_ctrlMouseMove.reanchorTimer->start(8);
        }
    }
}

void InputConvertGame::onMouseMoveReanchorTimer()
{
    m_ctrlMouseMove.reanchoring = false;
    if (!m_gameMap || m_needBackMouseMove || !m_processMouseMove) {
        m_ctrlMouseMove.pendingDelta = QPointF(0.0, 0.0);
        return;
    }

    QPointF anchorPos = m_ctrlMouseMove.smallEyes
        ? m_keyMap.getMouseMoveMap().data.mouseMove.smallEyes.pos
        : m_keyMap.getMouseMoveMap().data.mouseMove.startPos;

    // Bias re-anchor inside safe open camera corridor [0.52, 0.72] for maximum runway
    if (!m_ctrlMouseMove.smallEyes && anchorPos.x() >= 0.48 && anchorPos.x() <= 0.76) {
        if (m_ctrlMouseMove.lastSwipeDirX < 0) {
            anchorPos.setX(qMin(0.72, anchorPos.x() + 0.07));
        } else if (m_ctrlMouseMove.lastSwipeDirX > 0) {
            anchorPos.setX(qMax(0.52, anchorPos.x() - 0.10));
        }
    }

    mouseMoveStartTouchAt(anchorPos);
    startMouseMoveTimer();

    if (!m_ctrlMouseMove.pendingDelta.isNull()) {
        stepMouseMoveSmoothing(0.65);
        if (!m_ctrlMouseMove.pendingDelta.isNull() && !m_ctrlMouseMove.reanchoring
            && m_ctrlMouseMove.smoothTimer && !m_ctrlMouseMove.smoothTimer->isActive()) {
            m_ctrlMouseMove.smoothTimer->start();
        }
    }
}

void InputConvertGame::startMouseMoveTimer()
{
    stopMouseMoveTimer();
    m_ctrlMouseMove.timer = startTimer(650);
}

void InputConvertGame::stopMouseMoveTimer()
{
    if (0 != m_ctrlMouseMove.timer) {
        killTimer(m_ctrlMouseMove.timer);
        m_ctrlMouseMove.timer = 0;
    }
}

bool InputConvertGame::switchGameMap()
{
    m_gameMap = !m_gameMap;
    qInfo() << QString("current keymap mode: %1").arg(m_gameMap ? "custom" : "normal");

    if (!m_keyMap.isValidMouseMoveMap()) {
        return m_gameMap;
    }
    // grab cursor and set cursor only mouse move map
    emit grabCursor(m_gameMap);
    hideMouseCursor(m_gameMap);

    if (!m_gameMap) {
        stopMouseMoveTimer();
        resetMouseMoveSmoothing();
        mouseMoveStopTouch();
        m_ctrlMouseMove.lastPos = QPointF(0.0, 0.0);
        // Cleanly release any active WASD steer-wheel touch when exiting keymap mode
        if (m_ctrlSteerWheel.delayData.timer && m_ctrlSteerWheel.delayData.timer->isActive()) {
            m_ctrlSteerWheel.delayData.timer->stop();
        }
        m_ctrlSteerWheel.delayData.queuePos.clear();
        m_ctrlSteerWheel.delayData.queueTimer.clear();
        if (m_ctrlSteerWheel.delayData.pressedNum > 0) {
            int sid = getTouchID(m_ctrlSteerWheel.touchKey);
            if (sid >= 0) {
                sendTouchUpEvent(sid, m_ctrlSteerWheel.delayData.currentPos);
            }
            detachTouchID(m_ctrlSteerWheel.touchKey);
        }
        m_ctrlSteerWheel.pressedUp = false;
        m_ctrlSteerWheel.pressedDown = false;
        m_ctrlSteerWheel.pressedLeft = false;
        m_ctrlSteerWheel.pressedRight = false;
        m_ctrlSteerWheel.delayData.pressedNum = 0;
    } else {
        resetMouseMoveSmoothing();
        m_ctrlMouseMove.lastPos = QPointF(0.0, 0.0);
    }

    return m_gameMap;
}

void InputConvertGame::hideMouseCursor(bool hide)
{
    if (hide) {
        QGuiApplication::setOverrideCursor(QCursor(Qt::BlankCursor));
    } else {
        QGuiApplication::restoreOverrideCursor();
    }
}

void InputConvertGame::timerEvent(QTimerEvent *event)
{
    if (m_ctrlMouseMove.timer == event->timerId()) {
        stopMouseMoveTimer();
        // Don't auto-reset view when smallEyes mode or active smoothing/re-anchoring is running
        if (!m_ctrlMouseMove.smallEyes && !m_ctrlMouseMove.reanchoring && m_ctrlMouseMove.pendingDelta.isNull()) {
            mouseMoveStopTouch();
        }
    }
}
