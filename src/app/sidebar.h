// RB-Files: the places on the left: home and its folders, drives, and the bin. (MIT)
#pragma once

#include <QTreeWidget>

namespace rbfiles {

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
    QTreeWidgetItem *section(const QString &title);
    void addPlace(QTreeWidgetItem *section, const QString &label, const QString &path, const QString &icon);
};

QString trashFilesPath();   // where the bin's files are, or empty where RB-Files can't show it

} // namespace rbfiles
