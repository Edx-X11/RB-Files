// RB-Files: the window. Places on the left, the folder in the middle (icons or details), what's
// selected on the right. (MIT)
#pragma once

#include "iconprovider.h"
#include "palette.h"

#include <QFileInfo>
#include <QMainWindow>
#include <QModelIndex>
#include <QSettings>

class QAbstractItemView;
class QAction;
class QFrame;
class QPushButton;
class QFileSystemModel;
class QLabel;
class QLineEdit;
class QListView;
class QMenu;
class QStackedWidget;
class QTabBar;
class QToolButton;
class QTreeView;

namespace rbfiles {

class InfoPanel;
class PathBar;
class Sidebar;
class Thumbnails;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString &theme = {}, QWidget *parent = nullptr);
    void navigate(const QString &path, bool remember = true);
    void selectName(const QString &name);   // for --select, and after creating something
    void newTab(const QString &path);
    bool restoreTabs();                     // the tabs open last time; false if there were none
    QString currentPath() const { return m_path; }

protected:
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void buildActions();
    void buildLayout();
    void applyTheme();
    void setViewMode(bool details);
    QAbstractItemView *view() const;
    QList<QFileInfo> selected() const;
    QStringList selectedPaths() const;
    void selectionChanged();
    void updateStatus();
    void activate(const QModelIndex &index);
    void openFile(const QString &path);
    void contextMenu(const QPoint &pos);

    void goBack();
    void goForward();
    void goUp();
    void newFolder();
    void newFile();
    void renameSelected();
    void copySelected(bool cut);
    void paste();
    void trashSelected();
    void deleteSelected();
    void copyPath();
    void openTerminal(const QString &folder, const QString &command = {});
    void runScript(const QString &file);
    void openWith(const QString &program, const QString &file);
    void report(const QStringList &failed, const QString &what);
    void switchToTab(int index);
    void closeTab(int index);
    void syncTab();
    void afterOperation(const QStringList &created);

    QSettings m_settings;
    QString m_themeSetting;
    const Palette *m_palette = nullptr;
    QString m_path;
    QStringList m_back, m_forward;

    IconProvider m_icons;
    QFileSystemModel *m_model = nullptr;
    QStackedWidget *m_views = nullptr;
    QListView *m_iconView = nullptr;
    QTreeView *m_detailView = nullptr;
    Sidebar *m_sidebar = nullptr;
    PathBar *m_pathBar = nullptr;
    InfoPanel *m_info = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_free = nullptr;

    QAction *m_back_a, *m_forward_a, *m_up_a, *m_refresh_a, *m_newFolder_a, *m_newFile_a, *m_rename_a, *m_copy_a, *m_cut_a, *m_paste_a,
        *m_trash_a, *m_delete_a, *m_hidden_a, *m_icons_a, *m_details_a, *m_info_a, *m_terminal_a, *m_editPath_a, *m_find_a,
        *m_copyPath_a, *m_newWindow_a, *m_selectAll_a, *m_open_a;
    QToolButton *m_menuButton = nullptr;
    QAction *m_searchIcon = nullptr;

    // Tabs: each remembers its folder and its back and forward lists; the views show the current one.
    struct Tab {
        QString path;
        QStringList back, forward;
    };
    QTabBar *m_tabBar = nullptr;
    QList<Tab> m_tabs;
    int m_tab = -1;
    bool m_switching = false;
    QAction *m_thumbs_a = nullptr;
    QFrame *m_updateBanner = nullptr;
    QLabel *m_updateText = nullptr;
    QPushButton *m_updateNow = nullptr, *m_updateNotes = nullptr;
    bool m_updateDismissed = false;
    void updateBanner();
    Thumbnails *m_thumbs = nullptr;
    void updateThumbnailMode();
    QAction *m_newTab_a = nullptr, *m_closeTab_a = nullptr, *m_nextTab_a = nullptr, *m_prevTab_a = nullptr;
};

} // namespace rbfiles
