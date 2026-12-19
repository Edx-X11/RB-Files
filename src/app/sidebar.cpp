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
#include <QApplication>
#include <QHash>
#include <QPainter>
#include <QRegularExpression>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QThreadPool>
#include <QUrl>
#include <QStyle>

#include "files.h"

#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#if defined(Q_OS_UNIX)
#include <unistd.h>
#endif

namespace rbfiles {

static constexpr int PathRole = Qt::UserRole + 1;
static constexpr int TotalRole = Qt::UserRole + 2;   // a drive's size and free space, in bytes
static constexpr int FreeRole = Qt::UserRole + 3;
static constexpr int VolumesSectionRole = Qt::UserRole + 4;   // marks the Drives and Network sections

bool isNetworkFs(const QByteArray &fsType)
{
    const QByteArray fs = fsType.toLower();
    for (const char *n : {"cifs", "smb", "smbfs", "smb3", "nfs", "nfs4", "afpfs", "webdav", "davfs", "fuse.davfs", "fuse.sshfs",
                          "sshfs", "fuse.rclone", "fuse.s3fs", "ncpfs", "glusterfs", "fuse.glusterfs", "ceph", "9p", "virtiofs"})
        if (fs == n) return true;
    return false;
}

QString networkLabel(const QString &device, const QString &root)
{
    QString d = device;
    // //server/share (SMB) and \\server\share
    if (d.startsWith(QLatin1String("//")) || d.startsWith(QLatin1String("\\\\"))) {
        const QStringList parts = d.mid(2).split(QRegularExpression(QStringLiteral("[/\\\\]")), Qt::SkipEmptyParts);
        if (parts.size() >= 2) return QObject::tr("%1 on %2").arg(parts.last(), parts.first());
        if (parts.size() == 1) return parts.first();
    }
    // server:/export/path (NFS), user@host:path (SSHFS)
    const int colon = d.indexOf(QLatin1Char(':'));
    if (colon > 0 && !d.contains(QLatin1String("://"))) {
        QString host = d.left(colon);
        if (host.contains(QLatin1Char('@'))) host = host.mid(host.indexOf(QLatin1Char('@')) + 1);
        const QString path = d.mid(colon + 1);
        const QString name = QFileInfo(QDir::cleanPath(path)).fileName();
        return name.isEmpty() ? host : QObject::tr("%1 on %2").arg(name, host);
    }
    // a GVFS share: smb-share:server=nas,share=media / sftp:host=pi,user=me
    const QString base = QFileInfo(root).fileName();
    if (base.contains(QLatin1Char(':')) && base.contains(QLatin1Char('='))) {
        QHash<QString, QString> kv;
        for (const QString &pair : base.mid(base.indexOf(QLatin1Char(':')) + 1).split(QLatin1Char(','))) {
            const int eq = pair.indexOf(QLatin1Char('='));
            if (eq > 0) kv.insert(pair.left(eq), QUrl::fromPercentEncoding(pair.mid(eq + 1).toUtf8()));
        }
        const QString scheme = base.left(base.indexOf(QLatin1Char(':')));
        const QString server = kv.value(QStringLiteral("server"), kv.value(QStringLiteral("host")));
        if (kv.contains(QStringLiteral("share"))) return QObject::tr("%1 on %2").arg(kv.value(QStringLiteral("share")), server);
        if (!server.isEmpty()) return QStringLiteral("%1 (%2)").arg(server, scheme.toUpper());
    }
    const QString name = QFileInfo(root).fileName();
    return name.isEmpty() ? QDir::toNativeSeparators(root) : name;
}

QVector<Volume> scanVolumes()
{
    QVector<Volume> out;
    for (const QStorageInfo &v : QStorageInfo::mountedVolumes()) {
        if (!v.isValid() || !v.isReady()) continue;
        const QString root = v.rootPath();
        const QByteArray fs = v.fileSystemType().toLower();
        bool network = isNetworkFs(fs);
#ifdef Q_OS_WIN
        network = network || GetDriveTypeW(reinterpret_cast<const wchar_t *>(root.utf16())) == DRIVE_REMOTE;
#endif
        if (fs == "fuse.gvfsd-fuse") continue;   // GVFS's own mount: its shares are listed one by one below
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
        // the system's own mounts (/boot, /proc, snaps, containers) aren't drives you'd browse; network shares are
        // shown wherever they're mounted
        const bool user = network || root == QLatin1String("/") || root.startsWith(QLatin1String("/run/media/")) ||
                          root.startsWith(QLatin1String("/media/")) || root.startsWith(QLatin1String("/mnt/"));
        if (!user) continue;
#elif defined(Q_OS_MACOS)
        // the startup disk, and whatever is mounted in /Volumes; not the system's own hidden volumes
        const bool user = network || root == QLatin1String("/") ||
                          (root.startsWith(QLatin1String("/Volumes/")) && !root.startsWith(QLatin1String("/Volumes/com.apple.")));
        if (!user) continue;
#endif
        Volume vol;
        vol.root = root;
        vol.fs = QString::fromLatin1(fs);
        vol.device = QString::fromLocal8Bit(v.device());
        vol.network = network;
        vol.total = v.bytesTotal();
        vol.free = v.bytesAvailable();
        if (network) {
            vol.label = v.displayName() != root && !v.displayName().isEmpty() && !v.displayName().startsWith(QLatin1Char('/'))
                            ? v.displayName() : networkLabel(vol.device, root);
            vol.icon = QStringLiteral("folder-network");
        } else {
            vol.label = root == QLatin1String("/") ? QObject::tr("This computer") : v.displayName();
            if (vol.label.isEmpty()) vol.label = QDir::toNativeSeparators(root);
            vol.icon = QStringLiteral("drive-harddisk");
            if (root.startsWith(QLatin1String("/run/media/")) || root.startsWith(QLatin1String("/media/")) ||
                root.startsWith(QLatin1String("/Volumes/")) || fs.contains("vfat") || fs.contains("msdos") || fs.contains("exfat"))
                vol.icon = QStringLiteral("drive-removable-media");
            if (fs.contains("iso9660") || fs.contains("udf") || fs.contains("cd9660")) vol.icon = QStringLiteral("drive-optical");
        }
        out.append(vol);
    }
#if defined(Q_OS_LINUX)
    // shares opened through GVFS (GNOME Files, or "Connect to Server"): each is a folder under /run/user/UID/gvfs
    const QString gvfs = QStringLiteral("/run/user/%1/gvfs").arg(getuid());
    for (const QFileInfo &share : QDir(gvfs).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        Volume vol;
        vol.root = share.absoluteFilePath();
        vol.network = true;
        vol.fs = QStringLiteral("gvfs");
        vol.label = networkLabel(QString(), vol.root);
        vol.icon = QStringLiteral("folder-network");
        const QStorageInfo st(vol.root);
        vol.total = st.bytesTotal();
        vol.free = st.bytesAvailable();
        out.append(vol);
    }
#endif
    return out;
}

// Draws a drive with a bar under its name for how full it is, and the free space beside the bar.
class SidebarDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        if (index.data(TotalRole).toLongLong() > 0) s.setHeight(s.height() + option.fontMetrics.height() * 3 / 4 + 4);
        return s;
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const qint64 total = index.data(TotalRole).toLongLong();
        if (total <= 0) {
            QStyledItemDelegate::paint(p, option, index);
            return;
        }
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QWidget *w = opt.widget;
        QStyle *style = w ? w->style() : QApplication::style();
        // the background (hover, selection) as the style sheet draws it, then our own contents
        QStyleOptionViewItem bg = opt;
        bg.text.clear();
        bg.icon = QIcon();
        style->drawControl(QStyle::CE_ItemViewItem, &bg, p, w);

        const qint64 freeBytes = index.data(FreeRole).toLongLong();
        const double used = total > 0 ? double(total - freeBytes) / double(total) : 0;
        const QRect r = opt.rect.adjusted(6, 4, -8, -4);
        const int icon = opt.decorationSize.width();
        opt.icon.paint(p, QRect(r.left(), r.top() + (r.height() - icon) / 2, icon, icon));
        const int x = r.left() + icon + 8;
        const QFontMetrics fm(opt.font);
        const bool selected = opt.state & QStyle::State_Selected;
        const QColor text = opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
        p->setPen(text);
        p->setFont(opt.font);
        const QRect nameRect(x, r.top(), r.right() - x, fm.height());
        p->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(opt.text, Qt::ElideMiddle, nameRect.width()));

        QFont smallFont = opt.font;
        smallFont.setPointSizeF(smallFont.pointSizeF() * 0.8);
        const QFontMetrics sm(smallFont);
        const QString freeText = QObject::tr("%1 free").arg(QString::fromStdString(humanSize(quint64(std::max<qint64>(0, freeBytes)))));
        const int textW = sm.horizontalAdvance(freeText);
        const int lineY = r.top() + fm.height() + 3;
        const int barH = 5;
        const QRect bar(x, lineY + (sm.height() - barH) / 2, std::max(20, r.right() - x - textW - 8), barH);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        QColor trough = text;
        trough.setAlphaF(0.16);
        p->setBrush(trough);
        p->drawRoundedRect(bar, barH / 2.0, barH / 2.0);
        // the accent, or a warning red once it's nine-tenths full
        QColor fill = used >= 0.9 ? QColor(0xec, 0x7a, 0x98) : opt.palette.color(QPalette::Link);
        if (selected && used < 0.9) fill = opt.palette.color(QPalette::HighlightedText);
        p->setBrush(fill);
        const int fw = std::max(barH, int(bar.width() * std::clamp(used, 0.0, 1.0)));
        p->drawRoundedRect(QRect(bar.left(), bar.top(), fw, barH), barH / 2.0, barH / 2.0);
        QColor muted = text;
        muted.setAlphaF(0.7);
        p->setPen(muted);
        p->setFont(smallFont);
        p->drawText(QRect(bar.right() + 6, lineY, textW + 2, sm.height()), Qt::AlignLeft | Qt::AlignVCenter, freeText);
    }
};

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
    setMinimumWidth(190);
    setItemDelegate(new SidebarDelegate(this));
    // drives come and go, and fill up: look again every 20 seconds (the scan runs off the main thread)
    m_rescan.setInterval(20000);
    connect(&m_rescan, &QTimer::timeout, this, [this] { startScan(); });
    m_rescan.start();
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

    buildVolumeSections();   // from the last scan, so nothing jumps; then look again
    startScan();
    expandAll();
}

void Sidebar::startScan()
{
    if (m_scanning) return;   // one at a time: a share that has gone away can keep a scan waiting
    m_scanning = true;
    QPointer<Sidebar> self(this);
    QThreadPool::globalInstance()->start([self] {
        const QVector<Volume> found = scanVolumes();
        QMetaObject::invokeMethod(qApp, [self, found] { if (self) self->scanned(found); }, Qt::QueuedConnection);
    });
}

void Sidebar::scanned(const QVector<Volume> &volumes)
{
    m_scanning = false;
    QStringList before, after;
    for (const Volume &v : m_volumes) before << v.root + v.label;
    for (const Volume &v : volumes) after << v.root + v.label;
    m_volumes = volumes;
    if (before != after) {
        buildVolumeSections();   // a drive came or went
        return;
    }
    // the same drives: only their sizes change
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem *sec = topLevelItem(i);
        for (int j = 0; j < sec->childCount(); ++j) {
            QTreeWidgetItem *item = sec->child(j);
            for (const Volume &v : m_volumes)
                if (item->data(0, TotalRole).isValid() && item->data(0, PathRole).toString() == v.root) setVolumeData(item, v);
        }
    }
}

void Sidebar::setVolumeData(QTreeWidgetItem *item, const Volume &v)
{
    item->setData(0, TotalRole, v.total);
    item->setData(0, FreeRole, v.free);
    QString tip = QDir::toNativeSeparators(v.root);
    if (v.network && !v.device.isEmpty()) tip += QLatin1Char('\n') + v.device;
    if (v.total > 0) {
        const int pct = int(std::lround(100.0 * double(v.total - v.free) / double(v.total)));
        tip += QLatin1Char('\n') + tr("%1 free of %2 (%3% full)")
                                     .arg(QString::fromStdString(humanSize(quint64(v.free))), QString::fromStdString(humanSize(quint64(v.total))))
                                     .arg(pct);
    }
    if (!v.fs.isEmpty()) tip += QLatin1Char('\n') + v.fs;
    item->setToolTip(0, tip);
}

void Sidebar::buildVolumeSections()
{
    const QString selected = currentItem() ? currentItem()->data(0, PathRole).toString() : QString();
    // take away the old Drives and Network sections (they're always the last ones)
    for (int i = topLevelItemCount() - 1; i >= 0; --i) {
        QTreeWidgetItem *sec = topLevelItem(i);
        if (sec->data(0, VolumesSectionRole).toBool()) delete takeTopLevelItem(i);
    }
    for (const bool network : {false, true}) {   // Drives, then Network
        QTreeWidgetItem *sec = nullptr;
        for (const Volume &v : m_volumes) {
            if (v.network != network) continue;
            if (!sec) {
                sec = section(network ? tr("Network") : tr("Drives"));
                sec->setData(0, VolumesSectionRole, true);
            }
            addPlace(sec, v.label, v.root, v.icon);
            setVolumeData(sec->child(sec->childCount() - 1), v);
        }
    }
    expandAll();
    if (!selected.isEmpty()) showPath(selected);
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
