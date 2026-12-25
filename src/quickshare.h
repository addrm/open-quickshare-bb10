#ifndef QUICKSHARE_H
#define QUICKSHARE_H

#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QStringList>
#include <QVariantList>
#include <dns_sd.h>

class QSocketNotifier;
class Session;
class Discovery;
namespace bb { namespace system { class InvokeManager; class InvokeRequest; } }
namespace bb { namespace platform { class NotificationDialog; class Notification; } }
namespace bb { namespace cascades { namespace pickers { class FilePicker; } } }

// Quick Share over the Wi-Fi LAN, exposed to QML as "qs":
// receive (TCP server + mDNS advert), send (mDNS discovery + outbound session),
// history, settings, notifications and the BB10 Share menu.
class QuickShare : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString phase READ phase NOTIFY changed)   // idle|connecting|consent|waiting|receiving|sending|done|error
    Q_PROPERTY(QString direction READ direction NOTIFY changed) // in|out
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY settingsChanged)
    Q_PROPERTY(bool autoAccept READ autoAccept NOTIFY settingsChanged)
    Q_PROPERTY(QString peer READ peer NOTIFY changed)
    Q_PROPERTY(QString pin READ pin NOTIFY changed)
    Q_PROPERTY(QString offer READ offer NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QString result READ result NOTIFY changed)
    Q_PROPERTY(int resultCount READ resultCount NOTIFY changed) // the newest N history entries belong to the last transfer
    Q_PROPERTY(QString outgoingText READ outgoingText NOTIFY outgoingChanged)
    Q_PROPERTY(bool hasOutgoing READ hasOutgoing NOTIFY outgoingChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)
public:
    QuickShare(const QString &defaultName, const QString &downloadDir, QObject *parent = 0);
    ~QuickShare();
    void start();
    void setError(const QString &status) { set("error", status); }

    QString phase() const { return m_phase; }
    QString direction() const { return m_direction; }
    QString status() const { return m_status; }
    QString deviceName() const { return m_deviceName; }
    bool autoAccept() const { return m_autoAccept; }
    QString peer() const { return m_peer; }
    QString pin() const { return m_pin; }
    QString offer() const { return m_offer; }
    double progress() const { return m_progress; }
    QString result() const { return m_result; }
    int resultCount() const { return m_resultCount; }
    QString outgoingText() const;
    bool hasOutgoing() const { return !m_outFiles.isEmpty() || !m_outText.isEmpty(); }
    QVariantList devices() const;
    QVariantList history() const { return m_history; }

    Q_INVOKABLE void accept();
    Q_INVOKABLE void reject();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void pickFiles();
    Q_INVOKABLE void clearOutgoing();
    Q_INVOKABLE void sendTo(const QString &deviceId);
    Q_INVOKABLE void setDiscovering(bool on);
    Q_INVOKABLE void openItem(int historyIndex);
    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void setDeviceName(const QString &name);
    Q_INVOKABLE void setAutoAccept(bool on);

signals:
    void changed();
    void settingsChanged();
    void outgoingChanged();
    void devicesChanged();
    void historyChanged();
    void showSendTab();

private slots:
    void onNewConnection();
    void onFirstData();
    void onMdnsReadable();
    void onConsent(const QString &from, const QString &pin, const QString &offer);
    void onPinReady(const QString &from, const QString &pin);
    void onProgress(qint64 done, qint64 total);
    void onFinished(const QString &summary, const QVariantList &items);
    void onFailed(const QString &reason);
    void onInvoked(const bb::system::InvokeRequest &request);
    void onFilesPicked(const QStringList &files);
    void onConsentDialog();
    void onInvokeFinished();

private:
    void set(const QString &phase, const QString &status);
    void attach(Session *s, const QString &direction);
    void endSession();
    bool advertise();
    void stopAdvertising();
    QByteArray mdnsName() const;
    QByteArray endpointInfo() const;
    bool foreground() const;
    void notify(const QString &title, const QString &body);
    void toast(const QString &text);
    void setOutgoing(const QStringList &files, const QString &text);
    static void DNSSD_API registered(DNSServiceRef, DNSServiceFlags, DNSServiceErrorType err,
                                     const char *, const char *, const char *, void *ctx);

    QTcpServer server;
    DNSServiceRef mdns;
    QSocketNotifier *mdnsNotifier;
    Discovery *discovery;
    QPointer<Session> session;
    bb::system::InvokeManager *invoker;
    QPointer<bb::platform::NotificationDialog> consentDialog;
    bb::platform::Notification *hubNotif;
    bb::cascades::pickers::FilePicker *picker;
    QByteArray endpointId, identity;
    QString m_downloadDir;
    QString m_phase, m_direction, m_status, m_deviceName, m_peer, m_pin, m_offer, m_result;
    bool m_autoAccept;
    double m_progress;
    int m_resultCount;
    QStringList m_outFiles;
    QString m_outText;
    QVariantList m_history;
};

#endif
