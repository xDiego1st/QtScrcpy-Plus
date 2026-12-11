#include "overlaysyncbridge.h"
#include "adbhelper.h"

#include <QAbstractSocket>
#include <QCursor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonDocument>
#include <QProcess>
#include <QSaveFile>
#include <cmath>

namespace Companion {

OverlaySyncBridge::OverlaySyncBridge(QObject *parent)
    : QObject(parent)
{
    connect(&m_socket, &QTcpSocket::connected, this, &OverlaySyncBridge::onSocketConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &OverlaySyncBridge::onSocketDisconnected);
    connect(&m_socket, &QTcpSocket::readyRead, this, &OverlaySyncBridge::onSocketReadyRead);
    connect(&m_socket, &QAbstractSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (m_connected) {
            m_connected = false;
            emit connectionStateChanged(false, m_serial);
        }
    });

    m_reconnectTimer.setInterval(2200);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &OverlaySyncBridge::onReconnectTick);

    m_cursorTimer.setTimerType(Qt::PreciseTimer);
    m_cursorTimer.setInterval(16); // ~60Hz smooth cursor sync
    connect(&m_cursorTimer, &QTimer::timeout, this, &OverlaySyncBridge::onCursorTick);
}

OverlaySyncBridge::~OverlaySyncBridge()
{
    blockSignals(true);
    m_socket.blockSignals(true);
    stopSession();
}

void OverlaySyncBridge::setCursorTargetProvider(std::function<CursorTargetInfo(const QString &serial)> fn)
{
    m_cursorProvider = std::move(fn);
}

void OverlaySyncBridge::setKeymapResolver(std::function<QString()> getUserKeymapDir,
                                          std::function<QString()> getDefaultKeymapDir,
                                          std::function<QString()> getActiveProfile,
                                          std::function<QStringList()> getAllProfiles)
{
    m_getUserKeymapDir = std::move(getUserKeymapDir);
    m_getDefaultKeymapDir = std::move(getDefaultKeymapDir);
    m_getActiveProfile = std::move(getActiveProfile);
    m_getAllProfiles = std::move(getAllProfiles);
}

void OverlaySyncBridge::startSession(const QString &serial)
{
    const QString s = serial.trimmed();
    if (s.isEmpty()) return;
    if (m_active && m_serial == s) {
        if (!m_connected) setupAdbForwardAndConnect();
        return;
    }

    stopSession();
    m_serial = s;
    m_active = true;
    m_lastRecoilPacket.clear();
    setupAdbForwardAndConnect();
    m_reconnectTimer.start();
    m_cursorTimer.start();
}

void OverlaySyncBridge::stopSession()
{
    m_active = false;
    m_reconnectTimer.stop();
    m_cursorTimer.stop();
    m_recvBuf.clear();
    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_socket.abort();
    }
    if (m_connected) {
        m_connected = false;
        emit connectionStateChanged(false, m_serial);
    }
    m_serial.clear();
}

void OverlaySyncBridge::onReconnectTick()
{
    if (!m_active || m_serial.isEmpty()) return;
    if (m_socket.state() == QAbstractSocket::ConnectedState) {
        return;
    }
    if (m_socket.state() == QAbstractSocket::UnconnectedState) {
        setupAdbForwardAndConnect();
    }
}

void OverlaySyncBridge::setupAdbForwardAndConnect()
{
    if (!m_active || m_serial.isEmpty() || m_forwarding) return;
    m_forwarding = true;

    const QString adb = resolveAdbBinary();
    const QString serial = m_serial;
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, serial](int, QProcess::ExitStatus) {
                proc->deleteLater();
                m_forwarding = false;
                if (!m_active || m_serial != serial) return;
                if (m_socket.state() == QAbstractSocket::UnconnectedState) {
                    m_socket.connectToHost(QHostAddress::LocalHost, kOverlayPort);
                }
            });

    const QString tcpSpec = QStringLiteral("tcp:%1").arg(kOverlayPort);
    proc->start(adb, {QStringLiteral("-s"), serial, QStringLiteral("forward"), tcpSpec, tcpSpec});
}

void OverlaySyncBridge::onSocketConnected()
{
    m_socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);
    m_connected = true;
    m_lastCursorVisible = false;
    m_lastNormX = -1.0;
    m_lastNormY = -1.0;
    m_lastRecoilPacket.clear();

    emit connectionStateChanged(true, m_serial);
    emit statusLog(QStringLiteral("[OverlayBridge] Terhubung native ke QtScrcpy Plus Companion (USB TCP :%1) ✓").arg(kOverlayPort));

    sendLine(QStringLiteral("P"));
    pushActiveKeymapNow();
}

void OverlaySyncBridge::onSocketDisconnected()
{
    if (m_connected) {
        m_connected = false;
        emit connectionStateChanged(false, m_serial);
    }
}

void OverlaySyncBridge::sendLine(const QString &line)
{
    if (!m_connected || m_socket.state() != QAbstractSocket::ConnectedState) return;
    const QByteArray payload = (line + QLatin1Char('\n')).toUtf8();
    m_socket.write(payload);
}

void OverlaySyncBridge::pushActiveKeymapNow()
{
    if (!m_connected || !m_getActiveProfile) return;
    const QString active = m_getActiveProfile().trimmed();
    if (active.isEmpty()) return;

    if (m_getAllProfiles) {
        const QStringList all = m_getAllProfiles();
        sendLine(QStringLiteral("PROFILES %1 %2").arg(active, all.join(QLatin1Char(','))));
    }

    QString fullPath;
    if (m_getUserKeymapDir) {
        const QString cand = QDir(m_getUserKeymapDir()).filePath(active);
        if (QFileInfo::exists(cand)) fullPath = cand;
    }
    if (fullPath.isEmpty() && m_getDefaultKeymapDir) {
        const QString cand = QDir(m_getDefaultKeymapDir()).filePath(active);
        if (QFileInfo::exists(cand)) fullPath = cand;
    }
    if (fullPath.isEmpty()) return;

    QFile f(fullPath);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QByteArray b64 = f.readAll().toBase64();
    sendLine(QStringLiteral("K ") + QString::fromLatin1(b64));
}

void OverlaySyncBridge::broadcastRecoilTelemetry(const QString &state, const QString &scope,
                                                 int pullRateY, const QString &presetName)
{
    if (!m_connected) return;
    const QString b64Preset = QString::fromLatin1(presetName.toUtf8().toBase64());
    const QString pkt = QStringLiteral("R %1 %2 %3 %4")
        .arg(state, scope)
        .arg(pullRateY)
        .arg(b64Preset);
    if (pkt == m_lastRecoilPacket) return;
    m_lastRecoilPacket = pkt;
    sendLine(pkt);
}

void OverlaySyncBridge::setRemoteEditMode(bool enabled)
{
    if (m_connected) {
        sendLine(enabled ? QStringLiteral("E 1") : QStringLiteral("E 0"));
    } else if (!m_serial.isEmpty()) {
        // Fallback via Android service intent if TCP isn't connected yet
        const QString adb = resolveAdbBinary();
        QProcess::startDetached(adb, {QStringLiteral("-s"), m_serial, QStringLiteral("shell"),
                                      QStringLiteral("am"), QStringLiteral("start-foreground-service"),
                                      QStringLiteral("-n"),
                                      QStringLiteral("com.qtscrcpy.plus.companion/.OverlayService"),
                                      QStringLiteral("-a"),
                                      QStringLiteral("com.qtscrcpy.plus.companion.SET_EDIT"),
                                      QStringLiteral("--ez"), QStringLiteral("enabled"),
                                      enabled ? QStringLiteral("true") : QStringLiteral("false")});
    }
}

void OverlaySyncBridge::setRemoteLayoutVisible(bool visible)
{
    sendLine(visible ? QStringLiteral("L 1") : QStringLiteral("L 0"));
}

void OverlaySyncBridge::setRemoteCursorVisible(bool visible)
{
    sendLine(visible ? QStringLiteral("V 1") : QStringLiteral("V 0"));
}

void OverlaySyncBridge::sendCapturedKeyToPhone(const QString &qtKeyName, const QString &shortLabel)
{
    if (!m_connected || qtKeyName.trimmed().isEmpty()) return;
    const QString lbl = shortLabel.trimmed().isEmpty() ? qtKeyName.trimmed() : shortLabel.trimmed();
    sendLine(QStringLiteral("CAPTURED_KEY %1 %2").arg(qtKeyName.trimmed(), lbl));
}

void OverlaySyncBridge::onCursorTick()
{
    if (!m_connected || !m_cursorProvider) return;
    const CursorTargetInfo info = m_cursorProvider(m_serial);
    if (!info.valid || info.cursorGrabbed || !info.globalContentRect.isValid()) {
        if (m_lastCursorVisible) {
            m_lastCursorVisible = false;
            sendLine(QStringLiteral("C 0.5000 0.5000 0"));
        }
        return;
    }

    const QPoint gp = QCursor::pos();
    const QRect &rc = info.globalContentRect;
    if (!rc.contains(gp) || rc.width() <= 0 || rc.height() <= 0) {
        if (m_lastCursorVisible) {
            m_lastCursorVisible = false;
            sendLine(QStringLiteral("C 0.5000 0.5000 0"));
        }
        return;
    }

    const double nx = qBound(0.0, static_cast<double>(gp.x() - rc.left()) / rc.width(), 1.0);
    const double ny = qBound(0.0, static_cast<double>(gp.y() - rc.top()) / rc.height(), 1.0);

    if (!m_lastCursorVisible || std::fabs(nx - m_lastNormX) > 0.0015 || std::fabs(ny - m_lastNormY) > 0.0015) {
        m_lastCursorVisible = true;
        m_lastNormX = nx;
        m_lastNormY = ny;
        sendLine(QStringLiteral("C %1 %2 1").arg(nx, 0, 'f', 4).arg(ny, 0, 'f', 4));
    }
}

void OverlaySyncBridge::onSocketReadyRead()
{
    m_recvBuf.append(m_socket.readAll());
    while (true) {
        const int nl = m_recvBuf.indexOf('\n');
        if (nl < 0) break;
        const QString line = QString::fromUtf8(m_recvBuf.left(nl)).trimmed();
        m_recvBuf.remove(0, nl + 1);
        if (!line.isEmpty()) {
            handleIncomingLine(line);
        }
    }
}

void OverlaySyncBridge::handleIncomingLine(const QString &line)
{
    if (line.startsWith(QStringLiteral("SAVE_B64 ")) || line.startsWith(QStringLiteral("SAVE "))) {
        const int sp = line.indexOf(QLatin1Char(' '));
        const QByteArray decoded = QByteArray::fromBase64(line.mid(sp + 1).trimmed().toLatin1());
        const QString jsonText = QString::fromUtf8(decoded);
        const QString profile = m_getActiveProfile ? m_getActiveProfile().trimmed() : QString();
        if (!profile.isEmpty() && saveKeymapJsonAtomically(profile, jsonText)) {
            emit keymapSavedFromPhone(profile);
            sendLine(QStringLiteral("SAVED AUTO_APPLIED"));
            emit statusLog(QStringLiteral("[OverlayBridge] Edit layout dari HP disimpan ke %1 & langsung diterapkan!").arg(profile));
        } else {
            sendLine(QStringLiteral("SAVED ERR"));
        }
    } else if (line.startsWith(QStringLiteral("SWITCH_PROFILE "))) {
        const QString profile = line.mid(15).trimmed();
        if (!profile.isEmpty()) {
            emit profileSwitchRequestedFromPhone(profile);
        }
    } else if (line == QStringLiteral("SYNC_REQ")) {
        pushActiveKeymapNow();
    } else if (line == QStringLiteral("CAPTURE_KEY_REQ")) {
        emit remoteKeyCaptureRequested();
    }
}

bool OverlaySyncBridge::saveKeymapJsonAtomically(const QString &profileName, const QString &jsonText)
{
    if (!m_getUserKeymapDir) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8());
    if (!doc.isObject()) return false;

    const QString userDir = m_getUserKeymapDir();
    QDir().mkpath(userDir);
    const QString targetPath = QDir(userDir).filePath(profileName);
    const QString backupPath = targetPath + QStringLiteral(".orig.bak");
    if (QFileInfo::exists(targetPath) && !QFileInfo::exists(backupPath)) {
        QFile::copy(targetPath, backupPath);
    }

    QSaveFile sf(targetPath);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    sf.write(doc.toJson(QJsonDocument::Indented));
    return sf.commit();
}

} // namespace Companion
