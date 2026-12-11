#ifndef OVERLAYSYNCBRIDGE_H
#define OVERLAYSYNCBRIDGE_H

#include <QByteArray>
#include <QObject>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QTcpSocket>
#include <QTimer>
#include <functional>

namespace Companion {

class OverlaySyncBridge : public QObject
{
    Q_OBJECT
public:
    static constexpr quint16 kOverlayPort = 27199;

    struct CursorTargetInfo {
        bool valid = false;
        bool cursorGrabbed = false;
        QRect globalContentRect;
    };

    explicit OverlaySyncBridge(QObject *parent = nullptr);
    ~OverlaySyncBridge() override;

    void setCursorTargetProvider(std::function<CursorTargetInfo(const QString &serial)> fn);
    void setKeymapResolver(std::function<QString()> getUserKeymapDir,
                           std::function<QString()> getDefaultKeymapDir,
                           std::function<QString()> getActiveProfile,
                           std::function<QStringList()> getAllProfiles);

    void startSession(const QString &serial);
    void stopSession();
    bool isConnected() const { return m_connected; }
    QString activeSerial() const { return m_serial; }

    void pushActiveKeymapNow();
    void broadcastRecoilTelemetry(const QString &state, const QString &scope,
                                  int pullRateY, const QString &presetName);
    void setRemoteEditMode(bool enabled);
    void setRemoteLayoutVisible(bool visible);
    void setRemoteCursorVisible(bool visible);
    void sendCapturedKeyToPhone(const QString &qtKeyName, const QString &shortLabel);

signals:
    void connectionStateChanged(bool connected, const QString &serial);
    void keymapSavedFromPhone(const QString &profileName);
    void profileSwitchRequestedFromPhone(const QString &profileName);
    void remoteKeyCaptureRequested();
    void statusLog(const QString &msg);

private slots:
    void onReconnectTick();
    void onCursorTick();
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketReadyRead();

private:
    void setupAdbForwardAndConnect();
    void sendLine(const QString &line);
    void handleIncomingLine(const QString &line);
    bool saveKeymapJsonAtomically(const QString &profileName, const QString &jsonText);

    QString m_serial;
    bool m_active = false;
    bool m_connected = false;
    bool m_forwarding = false;

    QTcpSocket m_socket;
    QByteArray m_recvBuf;
    QTimer m_reconnectTimer;
    QTimer m_cursorTimer;

    std::function<CursorTargetInfo(const QString &)> m_cursorProvider;
    std::function<QString()> m_getUserKeymapDir;
    std::function<QString()> m_getDefaultKeymapDir;
    std::function<QString()> m_getActiveProfile;
    std::function<QStringList()> m_getAllProfiles;

    double m_lastNormX = -1.0;
    double m_lastNormY = -1.0;
    bool m_lastCursorVisible = false;
    QString m_lastRecoilPacket;
};

} // namespace Companion

#endif // OVERLAYSYNCBRIDGE_H
