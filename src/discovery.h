#ifndef DISCOVERY_H
#define DISCOVERY_H

#include <QObject>
#include <QVariantList>
#include <dns_sd.h>

class QSocketNotifier;

// Finds Quick Share receivers on the Wi-Fi LAN: browse _FC9F5ED42C8A._tcp, resolve each
// service (TXT "n" = endpoint info), then look up its IPv4 address.
// Port of open-quickshare core_lib/src/hdl/mdns_discovery.rs.
class Discovery : public QObject {
    Q_OBJECT
public:
    explicit Discovery(QObject *parent = 0);
    ~Discovery();
    void setSelfName(const QByteArray &name) { selfName = name; }
    bool start();
    void stop();
    bool running() const { return conn != 0; }
    QVariantList devices() const; // maps {id, name, host, port}; only resolved ones

signals:
    void devicesChanged();

private slots:
    void onReadable();

private:
    struct Dev {
        Discovery *owner;
        QByteArray service;
        QString name, ip;
        quint16 port;
        DNSServiceRef resolveRef, addrRef;
    };
    void removeDev(int i);
    static void DNSSD_API browsed(DNSServiceRef, DNSServiceFlags, uint32_t, DNSServiceErrorType,
                                  const char *, const char *, const char *, void *);
    static void DNSSD_API resolved(DNSServiceRef, DNSServiceFlags, uint32_t, DNSServiceErrorType,
                                   const char *, const char *, uint16_t, uint16_t, const unsigned char *, void *);
    static void DNSSD_API addressed(DNSServiceRef, DNSServiceFlags, uint32_t, DNSServiceErrorType,
                                    const char *, const struct sockaddr *, uint32_t, void *);

    DNSServiceRef conn, browseRef;
    QSocketNotifier *notifier;
    QList<Dev *> devs;
    QList<DNSServiceRef> toFree; // freed after DNSServiceProcessResult returns
    QByteArray selfName;
};

#endif
