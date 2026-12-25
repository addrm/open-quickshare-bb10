#include "discovery.h"
#include "applog.h"

#include <QSocketNotifier>
#include <QHostAddress>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>

static const char *SERVICE_TYPE = "_FC9F5ED42C8A._tcp";

Discovery::Discovery(QObject *parent) : QObject(parent), conn(0), browseRef(0), notifier(0) {}

Discovery::~Discovery() { stop(); }

bool Discovery::start()
{
    if (conn) return true;
    if (DNSServiceCreateConnection(&conn) != kDNSServiceErr_NoError) { conn = 0; mlog("mDNS: koneksi gagal"); return false; }
    browseRef = conn;
    if (DNSServiceBrowse(&browseRef, kDNSServiceFlagsShareConnection, 0, SERVICE_TYPE, NULL, &Discovery::browsed, this)
        != kDNSServiceErr_NoError) {
        DNSServiceRefDeallocate(conn);
        conn = 0;
        mlog("mDNS: browse gagal");
        return false;
    }
    notifier = new QSocketNotifier(DNSServiceRefSockFD(conn), QSocketNotifier::Read, this);
    connect(notifier, SIGNAL(activated(int)), this, SLOT(onReadable()));
    mlog("mDNS: mulai mencari perangkat");
    return true;
}

void Discovery::stop()
{
    if (!conn) return;
    delete notifier;
    notifier = 0;
    qDeleteAll(devs);
    devs.clear();
    toFree.clear();
    DNSServiceRefDeallocate(conn); // also frees every subordinate ref
    conn = browseRef = 0;
    mlog("mDNS: berhenti mencari");
    emit devicesChanged();
}

void Discovery::onReadable()
{
    if (DNSServiceProcessResult(conn) != kDNSServiceErr_NoError) {
        mlog("mDNS: pencarian berhenti karena galat");
        stop();
        return;
    }
    foreach (DNSServiceRef r, toFree) DNSServiceRefDeallocate(r);
    toFree.clear();
}

QVariantList Discovery::devices() const
{
    QVariantList l;
    foreach (const Dev *d, devs) {
        if (d->ip.isEmpty()) continue;
        QVariantMap m;
        m["id"] = QString::fromUtf8(d->service);
        m["name"] = d->name.isEmpty() ? QString("Perangkat tanpa nama") : d->name;
        m["host"] = d->ip;
        m["port"] = d->port;
        l << m;
    }
    return l;
}

void Discovery::removeDev(int i)
{
    Dev *d = devs.takeAt(i);
    if (d->resolveRef) toFree << d->resolveRef;
    if (d->addrRef) toFree << d->addrRef;
    delete d;
}

void DNSSD_API Discovery::browsed(DNSServiceRef, DNSServiceFlags flags, uint32_t iface, DNSServiceErrorType err,
                                  const char *name, const char *type, const char *domain, void *ctx)
{
    Discovery *self = static_cast<Discovery *>(ctx);
    if (err != kDNSServiceErr_NoError || self->selfName == name) return;
    for (int i = 0; i < self->devs.size(); ++i) {
        if (self->devs[i]->service == name) {
            if (flags & kDNSServiceFlagsAdd) return; // already known
            mlog(QString("mDNS: hilang %1").arg(name));
            self->removeDev(i);
            emit self->devicesChanged();
            return;
        }
    }
    if (!(flags & kDNSServiceFlagsAdd)) return;
    Dev *d = new Dev;
    d->owner = self;
    d->service = name;
    d->port = 0;
    d->addrRef = 0;
    d->resolveRef = self->conn;
    if (DNSServiceResolve(&d->resolveRef, kDNSServiceFlagsShareConnection, iface, name, type, domain,
                          &Discovery::resolved, d) != kDNSServiceErr_NoError) {
        delete d;
        return;
    }
    self->devs << d;
    mlog(QString("mDNS: ditemukan %1, me-resolve...").arg(name));
}

// endpoint info: type byte | 16 identity bytes | name length | name (base64url, unpadded)
static QString nameFromTxt(uint16_t len, const unsigned char *txt)
{
    uint8_t vlen = 0;
    const void *v = TXTRecordGetValuePtr(len, txt, "n", &vlen);
    if (!v) return QString();
    QByteArray b64(static_cast<const char *>(v), vlen);
    b64.replace('-', '+').replace('_', '/');
    while (b64.size() % 4) b64.append('=');
    QByteArray ei = QByteArray::fromBase64(b64);
    if (ei.size() <= 17 || ei.size() < 18 + quint8(ei[17])) return QString();
    return QString::fromUtf8(ei.mid(18, quint8(ei[17])));
}

void DNSSD_API Discovery::resolved(DNSServiceRef ref, DNSServiceFlags, uint32_t iface, DNSServiceErrorType err,
                                   const char *, const char *host, uint16_t port, uint16_t txtLen,
                                   const unsigned char *txt, void *ctx)
{
    Dev *d = static_cast<Dev *>(ctx);
    Discovery *self = d->owner;
    self->toFree << ref;
    d->resolveRef = 0;
    if (err != kDNSServiceErr_NoError) return;
    d->name = nameFromTxt(txtLen, txt);
    d->port = ntohs(port);
    d->addrRef = self->conn;
    if (DNSServiceGetAddrInfo(&d->addrRef, kDNSServiceFlagsShareConnection, iface, kDNSServiceProtocol_IPv4,
                              host, &Discovery::addressed, d) != kDNSServiceErr_NoError)
        d->addrRef = 0;
}

void DNSSD_API Discovery::addressed(DNSServiceRef ref, DNSServiceFlags, uint32_t, DNSServiceErrorType err,
                                    const char *, const struct sockaddr *addr, uint32_t, void *ctx)
{
    Dev *d = static_cast<Dev *>(ctx);
    Discovery *self = d->owner;
    self->toFree << ref;
    d->addrRef = 0;
    if (err != kDNSServiceErr_NoError || !addr || addr->sa_family != AF_INET) return;
    d->ip = QHostAddress(ntohl(reinterpret_cast<const sockaddr_in *>(addr)->sin_addr.s_addr)).toString();
    mlog(QString("mDNS: \"%1\" di %2:%3").arg(d->name, d->ip).arg(d->port));
    emit self->devicesChanged();
}
