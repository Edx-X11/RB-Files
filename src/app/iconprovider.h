// RB-Files: icons for files and folders from the icon theme (RBiPlane), by MIME type, with RBI's
// own types and the special folders (Documents, Downloads...) named. (MIT)
#pragma once

#include <QFileIconProvider>
#include <QHash>
#include <QMimeDatabase>
#include <QMutex>

namespace rbfiles {

class IconProvider : public QFileIconProvider {
public:
    QIcon icon(IconType type) const override;
    QIcon icon(const QFileInfo &info) const override;
    QString type(const QFileInfo &info) const override;

    static QString folderIconName(const QString &path);   // "folder-documents" for ~/Documents...
    void clearCache()
    {
        QMutexLocker lock(&m_lock);
        m_cache.clear();
    }

private:
    QMimeDatabase m_mime;
    mutable QHash<QString, QIcon> m_cache;   // QFileSystemModel asks from its own thread too
    mutable QMutex m_lock;
};

} // namespace rbfiles
