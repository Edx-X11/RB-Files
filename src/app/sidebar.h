// RB-Files: the places on the left: home and its folders, pinned folders, drives with how full they are,
// network drives, and the bin. (MIT)
#pragma once

#include <QTimer>
#include <QTreeWidget>
#include <QVector>

namespace rbfiles {

// One mounted drive or network share, as a scan finds it.
struct Volume {
    QString root, label, icon, fs, device;
    qint64 total = 0, free = 0;   // bytes; 0 when it can't be told
    bool network = false;
};

// Every drive and network share worth showing, with its size. Can take a while (a network share that has gone
// away can keep a call waiting), so the sidebar runs it off the main thread.
QVector<Volume> scanVolumes();
QString networkLabel(const QString &device, const QString &root);   // "media on nas" from //nas/media and the like
bool isNetworkFs(const QByteArray &fs);

class Sidebar : public QTreeWidget {
    Q_OBJECT
public:
    explicit Sidebar(QWidget *parent = nullptr);
    void refresh();                         // drives come and go
    void showPath(const QString &path);     // highlights the place you're in, if it's one

    // Pinned folders, your own places, kept between runs (right-click a folder: Pin to the sidebar)
    QStringList pinned() const;
    bool isPinned(const QString &path) const;
    void setPinned(const QString &path, bool pinned);

signals:
    void placeChosen(const QString &path);
    void openInNewTab(const QString &path);

protected:
    void changeEvent(QEvent *event) override;   // the section titles take the theme's muted colour

private:
    void recolourSections();
    void startScan();
    void scanned(const QVector<Volume> &volumes);
    void buildVolumeSections();
    void setVolumeData(QTreeWidgetItem *item, const Volume &v);
    QVector<Volume> m_volumes;
    QTimer m_rescan;
    bool m_scanning = false;
    QTreeWidgetItem *section(const QString &title);
    void addPlace(QTreeWidgetItem *section, const QString &label, const QString &path, const QString &icon);
};

QString trashFilesPath();   // where the bin's files are, or empty where RB-Files can't show it

} // namespace rbfiles
