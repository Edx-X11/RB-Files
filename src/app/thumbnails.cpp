// RB-Files: picture thumbnails. (MIT)
#include "thumbnails.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPointer>
#include <QRunnable>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

namespace rbfiles {

Thumbnails::Thumbnails(QObject *parent) : QObject(parent), m_cache(400 * Size * Size * 4)   // about 26 MB of pictures
{
    m_pool.setMaxThreadCount(2);   // pictures shouldn't take over the computer
}

Thumbnails::~Thumbnails()
{
    m_pool.clear();
    m_pool.waitForDone();
}

bool Thumbnails::canThumbnail(const QString &path, qint64 size)
{
    if (size <= 0 || size > 64 * 1024 * 1024) return false;
    static const QSet<QString> kinds = {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("gif"),
                                        QStringLiteral("bmp"), QStringLiteral("webp"), QStringLiteral("ico"), QStringLiteral("svg"),
                                        QStringLiteral("tga"), QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("ppm"),
                                        QStringLiteral("pgm"), QStringLiteral("pbm")};
    return kinds.contains(QFileInfo(path).suffix().toLower());
}

static QString cacheRoot()
{
#if defined(Q_OS_LINUX) || defined(Q_OS_FREEBSD)
    QString base = qEnvironmentVariable("XDG_CACHE_HOME");
    if (base.isEmpty()) base = QDir::homePath() + QStringLiteral("/.cache");
    return base + QStringLiteral("/thumbnails/normal");
#else
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/thumbnails/normal");
#endif
}

QString Thumbnails::cacheFile(const QString &path)
{
    const QByteArray uri = QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toEncoded();
    return cacheRoot() + QLatin1Char('/') + QString::fromLatin1(QCryptographicHash::hash(uri, QCryptographicHash::Md5).toHex()) +
           QStringLiteral(".png");
}

QImage Thumbnails::make(const QString &path, const QDateTime &mtime, bool writeCache)
{
    const QString uri = QString::fromUtf8(QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toEncoded());
    const QString stamp = QString::number(mtime.toSecsSinceEpoch());
    const QString cached = cacheFile(path);
    // a thumbnail another app (or RB-Files) already made, if it's for this version of the file
    {
        QImageReader r(cached);
        if (r.canRead() && r.text(QStringLiteral("Thumb::URI")) == uri && r.text(QStringLiteral("Thumb::MTime")) == stamp) {
            QImage img = r.read();
            if (!img.isNull()) return img;
        }
    }
    QImageReader reader(path);
    reader.setAutoTransform(true);   // phone photos stand the right way up
    const QSize full = reader.size();
    if (!full.isValid() && !reader.canRead()) return {};
    if (full.isValid()) {
        if (qint64(full.width()) * full.height() > 200LL * 1000 * 1000) return {};   // a picture that big isn't worth decoding here
        if (full.width() > Size || full.height() > Size) reader.setScaledSize(full.scaled(Size, Size, Qt::KeepAspectRatio));
    }
    QImage img = reader.read();
    if (img.isNull()) return {};
    if (img.width() > Size || img.height() > Size) img = img.scaled(Size, Size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img = img.convertToFormat(QImage::Format_ARGB32);
    if (writeCache && !QFileInfo(path).absoluteFilePath().startsWith(cacheRoot())) {
        img.setText(QStringLiteral("Thumb::URI"), uri);
        img.setText(QStringLiteral("Thumb::MTime"), stamp);
        img.setText(QStringLiteral("Thumb::Size"), QString::number(QFileInfo(path).size()));
        img.setText(QStringLiteral("Software"), QStringLiteral("RB-Files"));
        if (QDir().mkpath(cacheRoot())) {
            QFile::setPermissions(cacheRoot(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
            QSaveFile out(cached);   // written whole or not at all, as the spec asks
            if (out.open(QIODevice::WriteOnly) && img.save(&out, "PNG")) {
                out.commit();
                QFile::setPermissions(cached, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
            }
        }
    }
    return img;
}

QImage Thumbnails::get(const QString &path, const QDateTime &mtime, qint64 size)
{
    const QString key = path + QLatin1Char('|') + QString::number(mtime.toMSecsSinceEpoch());
    QMutexLocker lock(&m_lock);
    if (QImage *img = m_cache.object(key)) return *img;
    if (m_pending.contains(key) || m_failed.contains(key) || !canThumbnail(path, size)) return {};
    m_pending.insert(key);
    const quint64 generation = m_generation;
    QPointer<Thumbnails> self(this);
    m_pool.start([self, key, path, mtime, generation] {
        if (!self) return;
        {
            QMutexLocker l(&self->m_lock);
            if (generation != self->m_generation) {   // the folder changed before this one's turn
                self->m_pending.remove(key);
                return;
            }
        }
        const QImage img = make(path, mtime);
        QMetaObject::invokeMethod(self, [self, key, path, img] { if (self) self->finished(key, path, img); }, Qt::QueuedConnection);
    });
    return {};
}

void Thumbnails::finished(const QString &key, const QString &path, const QImage &img)
{
    {
        QMutexLocker lock(&m_lock);
        m_pending.remove(key);
        if (img.isNull()) {
            m_failed.insert(key);
            return;
        }
        m_cache.insert(key, new QImage(img), int(img.sizeInBytes()));
    }
    emit ready(path);
}

void Thumbnails::forgetPending()
{
    QMutexLocker lock(&m_lock);
    ++m_generation;
    m_pool.clear();
    m_pending.clear();
}

} // namespace rbfiles
