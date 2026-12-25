#include "applog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QStringList>
#include <cstdio>

static QtMsgHandler s_prev = 0;

QString AppLog::jalur()
{
    /* Absolut di bawah homePath: direktori kerja aplikasi BB10 hanya-baca. */
    return QDir::homePath() + "/oqs_log.txt";
}

static void bukaUlangStdout()
{
    const QByteArray p = QFile::encodeName(AppLog::jalur());
    if (std::freopen(p.constData(), "a", stdout))
        std::setvbuf(stdout, 0, _IOLBF, 0); /* per baris: crash tidak menelan log */
    std::freopen(p.constData(), "a", stderr);
}

static void pesanQt(QtMsgType type, const char *msg)
{
    const char *awal = "D ";
    if (type == QtWarningMsg)  awal = "W ";
    if (type == QtCriticalMsg) awal = "C ";
    if (type == QtFatalMsg)    awal = "F ";
    std::fprintf(stdout, "%s %s%s\n", QTime::currentTime().toString("HH:mm:ss").toLatin1().constData(), awal, msg);
    std::fflush(stdout);
    if (type == QtFatalMsg && s_prev) s_prev(type, msg);
}

void mlogPasang()
{
    const QString j = AppLog::jalur();
    QFileInfo fi(j);
    if (fi.exists() && fi.size() > 512 * 1024) { /* rotasi sederhana */
        QFile::remove(j + ".lama");
        QFile::rename(j, j + ".lama");
    }
    bukaUlangStdout();
    s_prev = qInstallMsgHandler(pesanQt);
    mlog("==== Open QuickShare dimulai ====");
}

void mlog(const QString &teks)
{
    std::fprintf(stdout, "%s %s\n", QTime::currentTime().toString("HH:mm:ss").toLatin1().constData(),
                 teks.toUtf8().constData());
    std::fflush(stdout);
}

int AppLog::ukuran() const
{
    QFileInfo fi(jalur());
    return fi.exists() ? int(fi.size()) : 0;
}

QString AppLog::isi(int baris) const
{
    QFile f(jalur());
    if (!f.open(QIODevice::ReadOnly)) return "(log belum ada)";
    const qint64 batas = 64 * 1024; /* hanya ekor berkas */
    const bool dipotong = f.size() > batas;
    if (dipotong) f.seek(f.size() - batas);
    QStringList semua = QString::fromUtf8(f.readAll()).split('\n', QString::SkipEmptyParts);
    if (dipotong && !semua.isEmpty()) semua.removeFirst(); /* baris terpotong */
    QStringList hasil;
    for (int i = semua.size() - 1; i >= 0 && hasil.size() < baris; --i) hasil.append(semua.at(i));
    return hasil.join("\n");
}

QString AppLog::salinKeDownloads() const
{
    const QString tujuan = QDir::currentPath() + "/shared/downloads/OpenQuickShare_log.txt";
    std::fflush(stdout);
    QFile::remove(tujuan);
    if (!QFile::copy(jalur(), tujuan)) {
        QFile::remove(tujuan); /* jangan tinggalkan salinan setengah jadi */
        mlog("GAGAL menyalin log ke " + tujuan);
        return QString();
    }
    mlog("log disalin ke " + tujuan);
    return tujuan;
}

void AppLog::tulis(const QString &teks) { mlog("[qml] " + teks); }

void AppLog::kosongkan()
{
    const QString j = jalur();
    std::fflush(stdout);
    QFile::remove(j + ".lama");
    QFile::copy(j, j + ".lama");
    /* Dipotong lewat aliran yang sama, bukan dihapus: stdout masih memegang berkasnya. */
    QFile::resize(j, 0);
    bukaUlangStdout();
    mlog("log dikosongkan (yang lama: oqs_log.txt.lama)");
}
