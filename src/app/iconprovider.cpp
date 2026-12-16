// RB-Files: icon provider. (MIT)
#include "iconprovider.h"
#include "files.h"

#include <QDir>
#include <QStandardPaths>

namespace rbfiles {

static QIcon themed(const QStringList &names)
{
    for (const QString &n : names)
        if (!n.isEmpty() && QIcon::hasThemeIcon(n)) return QIcon::fromTheme(n);
    return {};
}

QString IconProvider::folderIconName(const QString &path)
{
    const QString clean = QDir::cleanPath(path);
    if (clean == QDir::cleanPath(QDir::homePath())) return QStringLiteral("user-home");
    struct Place { QStandardPaths::StandardLocation where; const char *icon; };
    static const Place places[] = {
        {QStandardPaths::DesktopLocation, "user-desktop"}, {QStandardPaths::DocumentsLocation, "folder-documents"},
        {QStandardPaths::DownloadLocation, "folder-download"}, {QStandardPaths::MusicLocation, "folder-music"},
        {QStandardPaths::PicturesLocation, "folder-pictures"}, {QStandardPaths::MoviesLocation, "folder-videos"},
    };
    for (const auto &pl : places) {
        const QString loc = QStandardPaths::writableLocation(pl.where);
        if (!loc.isEmpty() && QDir::cleanPath(loc) == clean && clean != QDir::cleanPath(QDir::homePath()))
            return QString::fromLatin1(pl.icon);
    }
    const QString name = QFileInfo(clean).fileName().toLower();
    if (name == QLatin1String(".git")) return QStringLiteral("folder-git");
    if (name == QLatin1String("projects") || name == QLatin1String("repos") || name == QLatin1String("src"))
        return QStringLiteral("folder-code");
    if (name == QLatin1String("games") || name == QLatin1String("steam")) return QStringLiteral("folder-games");
    if (name == QLatin1String("vrchat") || name == QLatin1String("vr")) return QStringLiteral("folder-vr");
    if (name == QLatin1String("templates")) return QStringLiteral("folder-templates");
    if (name == QLatin1String("public")) return QStringLiteral("folder-publicshare");
    return QStringLiteral("folder");
}

QIcon IconProvider::icon(IconType type) const
{
    QIcon i;
    switch (type) {
    case Computer: i = themed({QStringLiteral("computer")}); break;
    case Desktop: i = themed({QStringLiteral("user-desktop")}); break;
    case Trashcan: i = themed({QStringLiteral("user-trash")}); break;
    case Network: i = themed({QStringLiteral("network-workgroup")}); break;
    case Drive: i = themed({QStringLiteral("drive-harddisk")}); break;
    case Folder: i = themed({QStringLiteral("folder")}); break;
    case File: i = themed({QStringLiteral("text-x-generic"), QStringLiteral("unknown")}); break;
    }
    return i.isNull() ? QFileIconProvider::icon(type) : i;
}

QIcon IconProvider::icon(const QFileInfo &info) const
{
    QString key;
    QStringList names;
    if (info.isRoot()) {
        names = {QStringLiteral("drive-harddisk")};
        key = QStringLiteral("root");
    } else if (info.isDir()) {
        const QString n = folderIconName(info.absoluteFilePath());
        names = {n, QStringLiteral("folder")};
        key = QStringLiteral("dir:") + n;
    } else {
        const QString rbi = QString::fromStdString(rbiIconName(info.fileName().toStdString()));
        const QMimeType mt = m_mime.mimeTypeForFile(info, QMimeDatabase::MatchExtension);
        names = {rbi, mt.iconName(), mt.genericIconName()};
        if (info.isExecutable() && !info.isDir() && mt.inherits(QStringLiteral("application/octet-stream")))
            names << QStringLiteral("application-x-executable");
        names << QStringLiteral("unknown") << QStringLiteral("text-x-generic");
        key = QStringLiteral("file:") + rbi + QLatin1Char('|') + mt.name();
    }
    {
        QMutexLocker lock(&m_lock);
        auto it = m_cache.constFind(key);
        if (it != m_cache.constEnd()) return *it;
    }
    QIcon i = themed(names);
    if (i.isNull()) i = QFileIconProvider::icon(info);   // the system's (Windows, macOS)
    QMutexLocker lock(&m_lock);
    m_cache.insert(key, i);
    return i;
}

QString IconProvider::type(const QFileInfo &info) const
{
    if (info.isDir()) return QObject::tr("Folder");
    const QString rbi = QString::fromStdString(rbiKind(info.fileName().toStdString()));
    if (!rbi.isEmpty()) return rbi;
    const QString comment = m_mime.mimeTypeForFile(info, QMimeDatabase::MatchExtension).comment();
    return comment.isEmpty() ? QFileIconProvider::type(info) : comment;
}

} // namespace rbfiles
