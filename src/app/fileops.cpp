// RB-Files: file operations. (MIT)
#include "fileops.h"
#include "files.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProgressDialog>

namespace rbfiles::fileops {
namespace {

QString name(const QString &p) { return QFileInfo(p).fileName(); }

class Progress {
public:
    Progress(const QString &title, qint64 total, QWidget *parent) : m_total(total)
    {
        m_dialog = new QProgressDialog(title, QObject::tr("Stop"), 0, 1000, parent);
        m_dialog->setWindowModality(Qt::WindowModal);
        m_dialog->setMinimumDuration(400);   // quick jobs never show it
        m_dialog->setAutoClose(false);
        m_dialog->setAutoReset(false);
        m_timer.start();
    }
    ~Progress() { delete m_dialog; }
    void label(const QString &text) { m_dialog->setLabelText(text); }
    bool advance(qint64 bytes)
    {
        m_done += bytes;
        if (m_timer.elapsed() > 50) {
            m_timer.restart();
            m_dialog->setValue(m_total > 0 ? int(qMin<qint64>(1000, m_done * 1000 / m_total)) : 0);
            QApplication::processEvents();
        }
        return !m_dialog->wasCanceled();
    }
    bool cancelled() const { return m_dialog->wasCanceled(); }

private:
    QProgressDialog *m_dialog;
    qint64 m_total, m_done = 0;
    QElapsedTimer m_timer;
};

qint64 sizeOf(const QString &path)
{
    QFileInfo fi(path);
    if (fi.isSymLink() || !fi.isDir()) return fi.isSymLink() ? 0 : fi.size();
    qint64 total = 0;
    QDirIterator it(path, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo f = it.fileInfo();
        if (f.isFile() && !f.isSymLink()) total += f.size();
    }
    return total;
}

bool copyFile(const QString &from, const QString &to, Progress &progress, QString *why)
{
    QFileInfo fi(from);
    if (fi.isSymLink()) {
        if (!QFile::link(fi.symLinkTarget(), to)) {
            *why = QObject::tr("couldn't make the link");
            return false;
        }
        return true;
    }
    QFile in(from), out(to);
    if (!in.open(QIODevice::ReadOnly)) {
        *why = in.errorString();
        return false;
    }
    if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        *why = out.errorString();
        return false;
    }
    QByteArray buf(1 << 20, Qt::Uninitialized);
    while (true) {
        const qint64 n = in.read(buf.data(), buf.size());
        if (n < 0) {
            *why = in.errorString();
            break;
        }
        if (n == 0) {
            out.setPermissions(in.permissions());
            out.setFileTime(fi.lastModified(), QFileDevice::FileModificationTime);
            return true;
        }
        if (out.write(buf.constData(), n) != n) {
            *why = out.errorString();
            break;
        }
        if (!progress.advance(n)) {
            *why = QObject::tr("stopped");
            break;
        }
    }
    out.close();
    out.remove();   // never leave half a file behind
    return false;
}

bool copyTree(const QString &from, const QString &to, Progress &progress, QString *why)
{
    QFileInfo fi(from);
    if (!fi.isDir() || fi.isSymLink()) return copyFile(from, to, progress, why);
    if (!QDir().mkpath(to)) {
        *why = QObject::tr("couldn't make the folder");
        return false;
    }
    const QDir src(from);
    const auto entries = src.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (const QFileInfo &e : entries) {
        if (!copyTree(e.absoluteFilePath(), to + QLatin1Char('/') + e.fileName(), progress, why)) return false;
    }
    QFile::setPermissions(to, QFile::permissions(from));
    return true;
}

bool removeTree(const QString &path)
{
    QFileInfo fi(path);
    if (fi.isDir() && !fi.isSymLink()) return QDir(path).removeRecursively();
    return QFile::remove(path);
}

QString freeName(const QString &dir, const QString &wanted)
{
    const QDir d(dir);
    if (!QFileInfo::exists(d.filePath(wanted)) && !QFileInfo(d.filePath(wanted)).isSymLink()) return wanted;
    return QString::fromStdString(copyName(wanted.toStdString(), [&](const std::string &n) {
        return QFileInfo::exists(d.filePath(QString::fromStdString(n)));
    }));
}

} // namespace

bool isInside(const QString &target, const QString &source)
{
    const QString t = QDir::cleanPath(QFileInfo(target).absoluteFilePath());
    const QString s = QDir::cleanPath(QFileInfo(source).absoluteFilePath());
    return t == s || t.startsWith(s + QLatin1Char('/'));
}

Result copyOrMove(const QStringList &sources, const QString &destDir, bool move, QWidget *parent)
{
    Result r;
    qint64 total = 0;
    for (const QString &s : sources) total += sizeOf(s);
    Progress progress(move ? QObject::tr("Moving…") : QObject::tr("Copying…"), total, parent);
    for (const QString &src : sources) {
        if (progress.cancelled()) {
            r.cancelled = true;
            break;
        }
        const QFileInfo fi(src);
        if (!fi.exists() && !fi.isSymLink()) {
            r.failed << name(src) + QObject::tr(": it isn't there any more");
            continue;
        }
        if (fi.isDir() && isInside(destDir, src)) {
            r.failed << name(src) + QObject::tr(": a folder can't go inside itself");
            continue;
        }
        if (move && QDir::cleanPath(fi.absolutePath()) == QDir::cleanPath(QFileInfo(destDir).absoluteFilePath()))
            continue;   // already here
        const QString target = QDir(destDir).filePath(freeName(destDir, fi.fileName()));
        progress.label(name(src));
        QString why;
        if (move && QDir().rename(src, target)) {   // same disk: instant
            r.created << target;
            continue;
        }
        if (!copyTree(src, target, progress, &why)) {
            removeTree(target);
            if (progress.cancelled()) {
                r.cancelled = true;
                break;
            }
            r.failed << name(src) + QStringLiteral(": ") + why;
            continue;
        }
        if (move && !removeTree(src)) r.failed << name(src) + QObject::tr(": copied, but couldn't remove the original");
        r.created << target;
    }
    return r;
}

Result moveToTrash(const QStringList &paths, QWidget *parent)
{
    Q_UNUSED(parent);
    Result r;
    for (const QString &p : paths) {
        if (!QFile::moveToTrash(p)) r.failed << name(p) + QObject::tr(": it couldn't go in the bin (it may be on a drive without one)");
    }
    return r;
}

Result removeForever(const QStringList &paths, QWidget *parent)
{
    Q_UNUSED(parent);
    Result r;
    for (const QString &p : paths)
        if (!removeTree(p)) r.failed << name(p) + QObject::tr(": couldn't delete it");
    return r;
}

QString newFolder(const QString &dir, const QString &wanted, QString *error)
{
    std::string why;
    if (badFileName(wanted.toStdString(), &why)) {
        *error = QString::fromStdString(why);
        return {};
    }
    const QString path = QDir(dir).filePath(freeName(dir, wanted));
    if (!QDir().mkdir(path)) {
        *error = QObject::tr("couldn't make the folder here");
        return {};
    }
    return path;
}

QString newFile(const QString &dir, const QString &wanted, QString *error)
{
    std::string why;
    if (badFileName(wanted.toStdString(), &why)) {
        *error = QString::fromStdString(why);
        return {};
    }
    const QString path = QDir(dir).filePath(freeName(dir, wanted));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        *error = f.errorString();
        return {};
    }
    return path;
}

QString rename(const QString &path, const QString &newName, QString *error)
{
    std::string why;
    if (badFileName(newName.toStdString(), &why)) {
        *error = QString::fromStdString(why);
        return {};
    }
    const QFileInfo fi(path);
    if (fi.fileName() == newName) return path;
    const QString target = fi.dir().filePath(newName);
    // a change of case only (notes -> Notes) is a real rename on case-insensitive disks too
    const bool caseOnly = fi.fileName().compare(newName, Qt::CaseInsensitive) == 0;
    if (!caseOnly && (QFileInfo::exists(target) || QFileInfo(target).isSymLink())) {
        *error = QObject::tr("there's already something called %1 here").arg(newName);
        return {};
    }
    if (!QDir().rename(path, target)) {
        if (caseOnly) {
            const QString temp = fi.dir().filePath(freeName(fi.absolutePath(), newName + QStringLiteral(".rename")));
            if (QDir().rename(path, temp) && QDir().rename(temp, target)) return target;
        }
        *error = QObject::tr("couldn't rename it");
        return {};
    }
    return target;
}

} // namespace rbfiles::fileops
