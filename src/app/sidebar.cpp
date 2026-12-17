// RB-Files: sidebar. (MIT)
#include "sidebar.h"
#include "iconprovider.h"

#include <QDir>
#include <QFileInfo>
#include <QHeaderView>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QEvent>
#include <QMenu>
#include <QSettings>

namespace rbfiles {

static constexpr int PathRole = Qt::UserRole + 1;

QString trashFilesPath()
{
#if defined(Q_OS_LINUX) || defined(Q_OS_FREEBSD)
    QString data = qEnvironmentVariable("XDG_DATA_HOME");
    if (data.isEmpty()) data = QDir::homePath() + QStringLiteral("/.local/share");
    return data + QStringLiteral("/Trash/files");
#elif defined(Q_OS_MACOS)
    // the Finder's bin; macOS only lets an app look inside it with Full Disk Access
    const QString bin = QDir::homePath() + QStringLiteral("/.Trash");
    return QDir(bin).isReadable() ? bin : QString();
#else
    return {};
#endif
}

Sidebar::Sidebar(QWidget *parent) : QTreeWidget(parent)
{
    setObjectName(QStringLiteral("sidebar"));
    setHeaderHidden(true);
    setRootIsDecorated(false);
    setIndentation(0);
    setIconSize(QSize(20, 20));
    setFocusPolicy(Qt::NoFocus);
    setMinimumWidth(170);
    connect(this, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        const QString path = item->data(0, PathRole).toString();
        if (!path.isEmpty()) emit placeChosen(path);
    });
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTreeWidgetItem *item = itemAt(pos);
        const QString path = item ? item->data(0, PathRole).toString() : QString();
        if (path.isEmpty()) return;
        QMenu menu(this);
        menu.addAction(tr("Open"), this, [this, path] { emit placeChosen(path); });
        menu.addAction(tr("Open in a new tab"), this, [this, path] { emit openInNewTab(path); });
        if (isPinned(path)) {
            menu.addSeparator();
            menu.addAction(tr("Unpin from the sidebar"), this, [this, path] { setPinned(path, false); });
        }
        menu.exec(viewport()->mapToGlobal(pos));
    });
    refresh();
}

QTreeWidgetItem *Sidebar::section(const QString &title)
{
    auto *s = new QTreeWidgetItem(this, {title.toUpper()});
    s->setFlags(Qt::ItemIsEnabled);
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 0.8);
    f.setBold(true);
    f.setLetterSpacing(QFont::PercentageSpacing, 110);
    s->setFont(0, f);
    s->setForeground(0, palette().color(QPalette::PlaceholderText));
    s->setExpanded(true);
    return s;
}

void Sidebar::addPlace(QTreeWidgetItem *sec, const QString &label, const QString &path, const QString &icon)
{
    auto *item = new QTreeWidgetItem(sec, {label});
    item->setData(0, PathRole, path);
    item->setToolTip(0, QDir::toNativeSeparators(path));
    QIcon i = QIcon::fromTheme(icon);
    if (i.isNull()) i = QIcon::fromTheme(QStringLiteral("folder"));
    item->setIcon(0, i);
}

void Sidebar::refresh()
{
    clear();
    auto *places = section(tr("Places"));
    const QString home = QDir::homePath();
    addPlace(places, tr("Home"), home, QStringLiteral("user-home"));
    struct Std { QStandardPaths::StandardLocation where; const char *label; };
    const Std std[] = {{QStandardPaths::DesktopLocation, QT_TR_NOOP("Desktop")},
                       {QStandardPaths::DocumentsLocation, QT_TR_NOOP("Documents")},
                       {QStandardPaths::DownloadLocation, QT_TR_NOOP("Downloads")},
                       {QStandardPaths::PicturesLocation, QT_TR_NOOP("Pictures")},
                       {QStandardPaths::MusicLocation, QT_TR_NOOP("Music")},
                       {QStandardPaths::MoviesLocation, QT_TR_NOOP("Videos")}};
    for (const auto &s : std) {
        const QString p = QStandardPaths::writableLocation(s.where);
        if (!p.isEmpty() && QDir::cleanPath(p) != QDir::cleanPath(home) && QFileInfo(p).isDir())
            addPlace(places, tr(s.label), p, IconProvider::folderIconName(p));
    }
    const QString trash = trashFilesPath();
    if (!trash.isEmpty() && (QFileInfo(trash).isDir() || QDir().mkpath(trash))) {   // the bin's folder appears on first use; make it so it can be opened
        const bool full = QDir(trash).exists() && !QDir(trash).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
        addPlace(places, tr("Bin"), trash, full ? QStringLiteral("user-trash-full") : QStringLiteral("user-trash"));
    }

    const QStringList pins = pinned();
    if (!pins.isEmpty()) {
        auto *pinnedSection = section(tr("Pinned"));
        for (const QString &p : pins) {
            if (!QFileInfo(p).isDir()) continue;   // unplugged or gone: it comes back when the folder does
            QString label = QFileInfo(p).fileName();
            if (label.isEmpty()) label = QDir::toNativeSeparators(p);
            addPlace(pinnedSection, label, p, IconProvider::folderIconName(p));
        }
        if (pinnedSection->childCount() == 0) delete pinnedSection;
    }

    auto *drives = section(tr("Drives"));
    for (const QStorageInfo &v : QStorageInfo::mountedVolumes()) {
        if (!v.isValid() || !v.isReady()) continue;
        const QString root = v.rootPath();
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
        // the system's own mounts (/boot, /proc, snaps, containers) aren't drives you'd browse
        const bool user = root == QLatin1String("/") || root.startsWith(QLatin1String("/run/media/")) ||
                          root.startsWith(QLatin1String("/media/")) || root.startsWith(QLatin1String("/mnt/"));
        if (!user) continue;
#elif defined(Q_OS_MACOS)
        // the startup disk, and whatever is mounted in /Volumes; not the system's own hidden volumes
        const bool user = root == QLatin1String("/") ||
                          (root.startsWith(QLatin1String("/Volumes/")) && !root.startsWith(QLatin1String("/Volumes/com.apple.")));
        if (!user) continue;
#endif
        QString label = v.displayName();
        if (root == QLatin1String("/")) label = tr("This computer");
        if (label.isEmpty()) label = QDir::toNativeSeparators(root);
        const QByteArray fs = v.fileSystemType().toLower();
        QString icon = QStringLiteral("drive-harddisk");
        if (root.startsWith(QLatin1String("/run/media/")) || root.startsWith(QLatin1String("/media/")) ||
            root.startsWith(QLatin1String("/Volumes/")) || fs.contains("vfat") || fs.contains("msdos") ||
            fs.contains("exfat"))
            icon = QStringLiteral("drive-removable-media");
        if (fs.contains("iso9660") || fs.contains("udf") || fs.contains("cd9660")) icon = QStringLiteral("drive-optical");
        addPlace(drives, label, root, icon);
    }
    if (drives->childCount() == 0) delete drives;
    expandAll();
}

static QSettings &pinStore()
{
    static QSettings s(QStringLiteral("RBIndustries"), QStringLiteral("RB-Files"));
    return s;
}

QStringList Sidebar::pinned() const
{
    return pinStore().value(QStringLiteral("pinned")).toStringList();
}

bool Sidebar::isPinned(const QString &path) const
{
    return pinned().contains(QDir::cleanPath(path));
}

void Sidebar::setPinned(const QString &path, bool pin)
{
    QStringList list = pinned();
    const QString clean = QDir::cleanPath(path);
    list.removeAll(clean);
    if (pin) list.append(clean);
    pinStore().setValue(QStringLiteral("pinned"), list);
    refresh();
}

void Sidebar::recolourSections()
{
    for (int i = 0; i < topLevelItemCount(); ++i) topLevelItem(i)->setForeground(0, palette().color(QPalette::PlaceholderText));
}

void Sidebar::changeEvent(QEvent *event)
{
    QTreeWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) recolourSections();
}

void Sidebar::showPath(const QString &path)
{
    const QString clean = QDir::cleanPath(path);
    QTreeWidgetItem *match = nullptr;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        auto *s = topLevelItem(i);
        for (int j = 0; j < s->childCount(); ++j)
            if (QDir::cleanPath(s->child(j)->data(0, PathRole).toString()) == clean) match = s->child(j);
    }
    setCurrentItem(match);
    if (!match) clearSelection();
}

} // namespace rbfiles
