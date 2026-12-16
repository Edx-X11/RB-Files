// RB-Files: copying, moving, renaming, the bin and deleting, with progress. A copy into a folder
// that already has that name keeps both: "notes (copy).txt". (MIT)
#pragma once

#include <QString>
#include <QStringList>

class QWidget;

namespace rbfiles::fileops {

struct Result {
    QStringList created;   // what's new in the destination (to select it)
    QStringList failed;    // "name: why"
    bool cancelled = false;
};

Result copyOrMove(const QStringList &sources, const QString &destDir, bool move, QWidget *parent);
Result moveToTrash(const QStringList &paths, QWidget *parent);
Result removeForever(const QStringList &paths, QWidget *parent);
QString newFolder(const QString &dir, const QString &name, QString *error);
QString newFile(const QString &dir, const QString &name, QString *error);
QString rename(const QString &path, const QString &newName, QString *error);   // the new path, or empty

// Unpacks a .zip (or .jar) or .rbicrate into a new folder beside it, named after it. A crate that
// has changed since it was sealed is unpacked only if the person says so.
Result unpackHere(const QString &archive, QWidget *parent);
bool canUnpack(const QString &fileName);

// True when target is source or inside it (a folder can't go into itself).
bool isInside(const QString &target, const QString &source);

} // namespace rbfiles::fileops
