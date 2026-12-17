// RB-Files: picture thumbnails for the icon view, made in the background. On Linux they're shared
// with other apps through the freedesktop thumbnail cache (~/.cache/thumbnails); elsewhere RB-Files
// keeps the same kind of cache in its own cache folder. (MIT)
#pragma once

#include <QCache>
#include <QDateTime>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QThreadPool>

namespace rbfiles {

class Thumbnails : public QObject {
    Q_OBJECT
public:
    explicit Thumbnails(QObject *parent = nullptr);
    ~Thumbnails() override;

    // Files RB-Files makes pictures of: PNG, JPEG, GIF, BMP, WebP, ICO, SVG and the like, up to 64 MB.
    static bool canThumbnail(const QString &path, qint64 size);

    // The thumbnail if it's ready (null otherwise: it's then made in the background, and ready()
    // says when). mtime keeps an edited picture from showing its old thumbnail.
    QImage get(const QString &path, const QDateTime &mtime, qint64 size);
    void forgetPending();   // a new folder: what was queued for the old one doesn't matter now

    static constexpr int Size = 128;   // the freedesktop "normal" size

    // the cache file for a path, per the freedesktop spec (MD5 of the file:// URI)
    static QString cacheFile(const QString &path);
    // makes (or reads from the cache) one thumbnail; used by the background jobs and the tests
    static QImage make(const QString &path, const QDateTime &mtime, bool writeCache = true);

signals:
    void ready(const QString &path);

private:
    void finished(const QString &key, const QString &path, const QImage &img);

    QThreadPool m_pool;
    QCache<QString, QImage> m_cache;   // by path and mtime
    QSet<QString> m_pending;
    QSet<QString> m_failed;
    QMutex m_lock;
    quint64 m_generation = 0;
};

} // namespace rbfiles
