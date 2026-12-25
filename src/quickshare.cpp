#include "quickshare.h"
#include "inbound.h"
#include "outbound.h"
#include "discovery.h"
#include "crypto.h"
#include "applog.h"

#include <QTcpSocket>
#include <QSocketNotifier>
#include <QSettings>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QUrl>
#include <QRegExp>
#include <arpa/inet.h>

#include <bb/cascades/Application>
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>
#include <bb/system/InvokeTargetReply>
#include <bb/system/Clipboard>
#include <bb/system/SystemToast>
#include <bb/system/SystemUiButton>
#include <bb/platform/Notification>
#include <bb/platform/NotificationDialog>
#include <bb/cascades/pickers/FilePicker>

using namespace bb::system;

static const char *OPEN_TARGET = "io.github.openquickshare.bb10.open"; // bar-descriptor invoke-target
static const int MAX_HISTORY = 100;

static QByteArray base64Url(const QByteArray &d)
{
    QByteArray b = d.toBase64();
    b.replace('+', '-').replace('/', '_');
    while (b.endsWith('=')) b.chop(1);
    return b;
}

QuickShare::QuickShare(const QString &defaultName, const QString &downloadDir, QObject *parent)
    : QObject(parent), mdns(0), mdnsNotifier(0), discovery(new Discovery(this)),
      invoker(new InvokeManager(this)), hubNotif(0), picker(0), m_downloadDir(downloadDir),
      m_phase("idle"), m_direction("in"), m_progress(0), m_resultCount(0)
{
    const char alnum[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    QByteArray r = crypto::random(4);
    for (int i = 0; i < 4; ++i) endpointId.append(alnum[quint8(r[i]) % 36]);
    identity = crypto::random(16);
    discovery->setSelfName(mdnsName());

    QSettings s;
    m_deviceName = s.value("deviceName", defaultName).toString();
    m_autoAccept = s.value("autoAccept", false).toBool();
    m_history = s.value("history").toList();

    connect(&server, SIGNAL(newConnection()), this, SLOT(onNewConnection()));
    connect(discovery, SIGNAL(devicesChanged()), this, SIGNAL(devicesChanged()));
    connect(invoker, SIGNAL(invoked(const bb::system::InvokeRequest &)),
            this, SLOT(onInvoked(const bb::system::InvokeRequest &)));
}

QuickShare::~QuickShare()
{
    stopAdvertising();
}

// ---------- receiving: TCP server + mDNS advert ----------

// Instance name: 0x23 | endpoint id (4) | service id FC9F5E | 0000, base64url (gen_mdns_name).
QByteArray QuickShare::mdnsName() const
{
    QByteArray n;
    n.append(char(0x23)).append(endpointId).append("\xFC\x9F\x5E\x00\x00", 5);
    return base64Url(n);
}

// TXT "n": device type byte | 16 identity bytes | name length | name (gen_mdns_endpoint_info).
QByteArray QuickShare::endpointInfo() const
{
    QByteArray name = m_deviceName.toUtf8().left(200);
    QByteArray e;
    e.append(char(1 << 1)); // device type: phone
    e.append(identity).append(char(name.size())).append(name);
    return base64Url(e);
}

void QuickShare::start()
{
    if (!server.listen(QHostAddress::Any, 0)) {
        set("error", "Gagal membuka port: " + server.errorString());
        return;
    }
    mlog(QString("server TCP di port %1, folder simpan %2").arg(server.serverPort()).arg(m_downloadDir));
    if (advertise()) set("idle", "Siap menerima. HP Android harus di Wi-Fi yang sama.");
}

bool QuickShare::advertise()
{
    QByteArray n = endpointInfo();
    TXTRecordRef txt;
    TXTRecordCreate(&txt, 0, 0);
    TXTRecordSetValue(&txt, "n", quint8(n.size()), n.constData());
    DNSServiceErrorType err = DNSServiceRegister(&mdns, 0, 0, mdnsName().constData(), "_FC9F5ED42C8A._tcp",
                                                 NULL, NULL, htons(server.serverPort()),
                                                 TXTRecordGetLength(&txt), TXTRecordGetBytesPtr(&txt),
                                                 &QuickShare::registered, this);
    TXTRecordDeallocate(&txt);
    if (err != kDNSServiceErr_NoError) {
        mdns = 0;
        set("error", QString("Gagal mengiklankan via mDNS (kode %1)").arg(err));
        return false;
    }
    mdnsNotifier = new QSocketNotifier(DNSServiceRefSockFD(mdns), QSocketNotifier::Read, this);
    connect(mdnsNotifier, SIGNAL(activated(int)), this, SLOT(onMdnsReadable()));
    mlog("mDNS: diiklankan sebagai \"" + m_deviceName + "\"");
    return true;
}

void QuickShare::stopAdvertising()
{
    delete mdnsNotifier;
    mdnsNotifier = 0;
    if (mdns) DNSServiceRefDeallocate(mdns);
    mdns = 0;
}

void QuickShare::onMdnsReadable()
{
    if (DNSServiceProcessResult(mdns) != kDNSServiceErr_NoError) {
        mdnsNotifier->setEnabled(false);
        set("error", "Layanan mDNS berhenti. Buka ulang aplikasi.");
    }
}

void DNSSD_API QuickShare::registered(DNSServiceRef, DNSServiceFlags, DNSServiceErrorType err,
                                      const char *, const char *, const char *, void *ctx)
{
    if (err != kDNSServiceErr_NoError)
        static_cast<QuickShare *>(ctx)->set("error", QString("Registrasi mDNS gagal (kode %1)").arg(err));
}

void QuickShare::onNewConnection()
{
    while (QTcpSocket *s = server.nextPendingConnection()) {
        // Peers probe the port (connect, then close at once) while discovering us:
        // it is a transfer only once the first bytes arrive.
        // shortcut: a peer that connects and stays silent keeps its socket, add a timeout if that piles up
        connect(s, SIGNAL(readyRead()), this, SLOT(onFirstData()));
        connect(s, SIGNAL(disconnected()), s, SLOT(deleteLater()));
    }
}

void QuickShare::onFirstData()
{
    QTcpSocket *s = qobject_cast<QTcpSocket *>(sender());
    if (!s) return;
    disconnect(s, SIGNAL(readyRead()), this, SLOT(onFirstData()));
    if (session) { // one transfer at a time
        mlog("koneksi masuk ditolak: masih ada transfer berjalan");
        s->abort();
        return;
    }
    disconnect(s, SIGNAL(disconnected()), s, SLOT(deleteLater())); // the session owns it now
    mlog("koneksi masuk dari " + s->peerAddress().toString());
    Session *in = new InboundSession(s, m_downloadDir, this);
    attach(in, "in");
    QMetaObject::invokeMethod(in, "onReadyRead"); // the first bytes are already buffered
}

// ---------- sessions ----------

void QuickShare::attach(Session *s, const QString &direction)
{
    session = s;
    connect(s, SIGNAL(consentRequested(QString, QString, QString)), this, SLOT(onConsent(QString, QString, QString)));
    connect(s, SIGNAL(pinReady(QString, QString)), this, SLOT(onPinReady(QString, QString)));
    connect(s, SIGNAL(progress(qint64, qint64)), this, SLOT(onProgress(qint64, qint64)));
    connect(s, SIGNAL(finished(QString, QVariantList)), this, SLOT(onFinished(QString, QVariantList)));
    connect(s, SIGNAL(failed(QString)), this, SLOT(onFailed(QString)));
    m_direction = direction;
    m_peer = s->peerName();
    m_pin.clear();
    m_offer.clear();
    m_result.clear();
    m_progress = 0;
    set("connecting", direction == "in" ? "Menghubungkan..." : "Menghubungi " + m_peer + "...");
}

void QuickShare::endSession()
{
    if (consentDialog) consentDialog->cancel();
    if (session) session->deleteLater();
    session = 0;
}

void QuickShare::onConsent(const QString &from, const QString &pin, const QString &offer)
{
    m_peer = from;
    m_pin = pin;
    m_offer = offer;
    if (m_autoAccept) {
        mlog("terima otomatis aktif");
        set("consent", "Diterima otomatis dari " + from);
        session->accept();
        return;
    }
    set("consent", "Kiriman masuk dari " + from);
    if (!foreground()) {
        // System dialog over other apps, so the offer is not missed while minimised.
        bb::platform::NotificationDialog *d = new bb::platform::NotificationDialog(this);
        d->setTitle("Quick Share dari " + from);
        d->setBody(offer + "\n\nPIN: " + pin);
        d->appendButton(new SystemUiButton("Terima", d));
        d->appendButton(new SystemUiButton("Tolak", d));
        connect(d, SIGNAL(finished(bb::platform::NotificationResult::Type)), this, SLOT(onConsentDialog()));
        consentDialog = d;
        d->show();
    }
}

void QuickShare::onConsentDialog()
{
    bb::platform::NotificationDialog *d = consentDialog;
    if (!d) return;
    consentDialog = 0; // answered: accept()/reject() must not cancel it again
    SystemUiButton *b = d->buttonSelection();
    if (b && b->label() == "Terima") accept();
    else if (b) reject();
    d->deleteLater();
}

void QuickShare::onPinReady(const QString &from, const QString &pin)
{
    m_peer = from;
    m_pin = pin;
    set("waiting", "Menunggu persetujuan di " + from + ". Pastikan PIN sama.");
}

void QuickShare::onProgress(qint64 done, qint64 total)
{
    double p = total > 0 ? double(done) / total : 0;
    if (m_phase == (m_direction == "in" ? "receiving" : "sending") && int(p * 100) == int(m_progress * 100)) {
        m_progress = p; // only redraw QML on whole-percent steps
        return;
    }
    m_progress = p;
    QString s = QString("%1 %2: %3%").arg(m_direction == "in" ? "Menerima dari" : "Mengirim ke", m_peer).arg(int(p * 100));
    set(m_direction == "in" ? "receiving" : "sending", s);
}

void QuickShare::onFinished(const QString &summary, const QVariantList &items)
{
    m_result = summary;
    m_resultCount = items.size();
    m_progress = 1;
    QString when = QDateTime::currentDateTime().toString("dd/MM HH:mm");
    foreach (const QVariant &v, items) {
        QVariantMap m = v.toMap();
        m["time"] = when;
        m["dir"] = m_direction;
        m["peer"] = m_peer;
        m_history.prepend(m);
    }
    while (m_history.size() > MAX_HISTORY) m_history.removeLast();
    QSettings().setValue("history", m_history);
    emit historyChanged();
    if (m_direction == "out") clearOutgoing();
    set("done", m_direction == "in" ? "Selesai menerima dari " + m_peer : "Selesai mengirim ke " + m_peer);
    if (!foreground())
        notify(m_direction == "in" ? "Diterima dari " + m_peer : "Terkirim ke " + m_peer, summary);
    endSession();
}

void QuickShare::onFailed(const QString &reason)
{
    set("error", "Gagal: " + reason);
    if (!foreground() && reason != "Dibatalkan") notify("Quick Share gagal", reason);
    endSession();
}

void QuickShare::accept() { if (consentDialog) consentDialog->cancel(); if (session) session->accept(); }
void QuickShare::reject() { if (consentDialog) consentDialog->cancel(); if (session) session->reject(); }
void QuickShare::cancel() { if (session) session->cancel(); }

// ---------- sending ----------

void QuickShare::setOutgoing(const QStringList &files, const QString &text)
{
    m_outFiles = files;
    m_outText = text;
    mlog(QString("kirim: disiapkan %1 file%2").arg(files.size()).arg(text.isEmpty() ? "" : " + teks"));
    emit outgoingChanged();
}

QString QuickShare::outgoingText() const
{
    if (!m_outText.isEmpty()) return "Teks: " + m_outText.left(200);
    if (m_outFiles.isEmpty()) return "Belum ada yang dipilih.";
    QStringList names;
    qint64 total = 0;
    foreach (const QString &f, m_outFiles) { names << QFileInfo(f).fileName(); total += QFileInfo(f).size(); }
    return QString("%1 file (%2 KB):\n%3").arg(names.size()).arg((total + 1023) / 1024).arg(names.join("\n"));
}

void QuickShare::clearOutgoing() { setOutgoing(QStringList(), QString()); }

void QuickShare::pickFiles()
{
    using namespace bb::cascades::pickers;
    if (!picker) {
        picker = new FilePicker(this);
        picker->setMode(FilePickerMode::PickerMultiple);
        picker->setType(FileType::Picture | FileType::Document | FileType::Music | FileType::Video | FileType::Other);
        picker->setTitle("Pilih file untuk dikirim");
        connect(picker, SIGNAL(fileSelected(const QStringList &)), this, SLOT(onFilesPicked(const QStringList &)));
    }
    picker->open();
}

void QuickShare::onFilesPicked(const QStringList &files)
{
    setOutgoing(files, QString());
}

QVariantList QuickShare::devices() const { return discovery->devices(); }

void QuickShare::setDiscovering(bool on)
{
    if (on) discovery->start(); else discovery->stop();
}

void QuickShare::sendTo(const QString &deviceId)
{
    if (session) { toast("Masih ada transfer berjalan"); return; }
    if (!hasOutgoing()) { toast("Pilih file dulu"); return; }
    foreach (const QVariant &v, discovery->devices()) {
        QVariantMap d = v.toMap();
        if (d["id"].toString() != deviceId) continue;
        attach(new OutboundSession(d["host"].toString(), d["port"].toUInt(), d["name"].toString(),
                                   m_deviceName, endpointId, m_outFiles, m_outText, this), "out");
        return;
    }
    toast("Perangkat sudah tidak terlihat");
}

// BB10 Share menu (bar-descriptor invoke-target ...share) and our own notifications.
void QuickShare::onInvoked(const InvokeRequest &req)
{
    mlog(QString("invoke: action=%1 mime=%2 uri=%3").arg(req.action(), req.mimeType(), req.uri().toString()));
    if (req.action() != "bb.action.SHARE") return;
    QStringList files;
    QString text;
    QString uri = req.uri().toString();
    if (req.mimeType().startsWith("filelist/")) {
        // data is a JSON list of {"uri": "file:///...", ...}
        QRegExp rx("\"uri\"\\s*:\\s*\"([^\"]+)\"");
        QString data = QString::fromUtf8(req.data());
        for (int pos = 0; (pos = rx.indexIn(data, pos)) != -1; pos += rx.matchedLength())
            files << QUrl::fromEncoded(rx.cap(1).toUtf8()).toLocalFile();
    } else if (uri.startsWith("file://")) {
        files << QUrl::fromEncoded(uri.toUtf8()).toLocalFile();
    } else if (!req.data().isEmpty()) {
        text = QString::fromUtf8(req.data());
    } else if (!uri.isEmpty()) {
        text = uri; // a shared link
    }
    if (files.isEmpty() && text.isEmpty()) { toast("Tidak ada yang bisa dikirim"); return; }
    setOutgoing(files, text);
    emit showSendTab();
}

// ---------- history, settings, helpers ----------

void QuickShare::openItem(int i)
{
    if (i < 0 || i >= m_history.size()) return;
    QVariantMap m = m_history[i].toMap();
    QString kind = m["kind"].toString(), value = m["value"].toString();
    if (kind == "text" || kind == "wifi") { copyText(value); return; }
    InvokeRequest req;
    req.setAction("bb.action.OPEN");
    if (kind == "url") {
        QUrl u(value, QUrl::TolerantMode); // comes from the peer: only web links may open
        if (u.scheme() != "http" && u.scheme() != "https") { copyText(value); return; }
        req.setTarget("sys.browser");
        req.setUri(u);
    } else {
        if (!QFile::exists(value)) { toast("File sudah tidak ada"); return; }
        req.setUri(QUrl::fromLocalFile(value));
    }
    InvokeTargetReply *r = invoker->invoke(req);
    mlog("buka " + kind + ": " + m["title"].toString());
    if (!r) { toast("Tidak bisa dibuka"); return; }
    connect(r, SIGNAL(finished()), this, SLOT(onInvokeFinished()));
}

void QuickShare::onInvokeFinished()
{
    InvokeTargetReply *r = qobject_cast<InvokeTargetReply *>(sender());
    if (!r) return;
    if (r->error() != InvokeReplyError::None) {
        mlog(QString("buka: ditolak sistem, kode %1").arg(int(r->error())));
        toast("Tidak ada aplikasi untuk membuka ini");
    }
    r->deleteLater();
}

void QuickShare::copyText(const QString &text)
{
    Clipboard c;
    c.clear();
    c.insert("text/plain", text.toUtf8());
    toast("Disalin ke clipboard");
}

void QuickShare::clearHistory()
{
    m_history.clear();
    QSettings().remove("history");
    m_resultCount = 0; // "Buka" on the last result pointed into the history
    emit changed();
    emit historyChanged();
}

void QuickShare::setDeviceName(const QString &name)
{
    QString n = name.trimmed();
    if (n.isEmpty() || n == m_deviceName) return;
    m_deviceName = n;
    QSettings().setValue("deviceName", n);
    emit settingsChanged();
    stopAdvertising(); // re-advertise so phones see the new name
    if (server.isListening()) advertise();
    toast("Nama perangkat disimpan");
}

void QuickShare::setAutoAccept(bool on)
{
    m_autoAccept = on;
    QSettings().setValue("autoAccept", on);
    mlog(QString("terima otomatis: %1").arg(on ? "ya" : "tidak"));
    emit settingsChanged();
}

bool QuickShare::foreground() const
{
    return bb::cascades::Application::instance()->isFullscreen();
}

void QuickShare::notify(const QString &title, const QString &body)
{
    if (!hubNotif) hubNotif = new bb::platform::Notification("oqs", this);
    hubNotif->setTitle(title);
    hubNotif->setBody(body);
    InvokeRequest open;
    open.setTarget(OPEN_TARGET);
    open.setAction("bb.action.OPEN");
    open.setMimeType("application/vnd.openquickshare");
    hubNotif->setInvokeRequest(open);
    hubNotif->notify();
}

void QuickShare::toast(const QString &text)
{
    SystemToast *t = new SystemToast(this);
    t->setBody(text);
    connect(t, SIGNAL(finished(bb::system::SystemUiResult::Type)), t, SLOT(deleteLater()));
    t->show();
}

void QuickShare::set(const QString &phase, const QString &status)
{
    if (status != m_status && phase != "receiving" && phase != "sending") mlog("status: " + status);
    m_phase = phase;
    m_status = status;
    emit changed();
}
