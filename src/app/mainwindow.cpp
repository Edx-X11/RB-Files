// RB-Files: the window. (MIT)
#include "mainwindow.h"
#include "thumbnails.h"
#include "updater.h"
#include "fileops.h"
#include "files.h"
#include "infopanel.h"
#include "pathbar.h"
#include "sidebar.h"
#include "theme.h"

#include <QAction>
#include <algorithm>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileSystemModel>
#include <QPen>
#include <QPainter>
#include <QPainterPath>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QProcess>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStorageInfo>
#include <QStyleHints>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>
#include <QPushButton>
#include <QFrame>

namespace rbfiles {

static QString findRbTerm();


// Sizes and dates the way the rest of RB-Files shows them: "14 KB", "16 Dec 2026, 13:56".
class FileModel : public QFileSystemModel {
public:
    using QFileSystemModel::QFileSystemModel;
    Thumbnails *thumbnails = nullptr;
    bool showThumbnails = false;   // in the icon view, when they're switched on

    void forgetThumbnails()
    {
        m_thumbIcons.clear();
        if (thumbnails) thumbnails->forgetPending();
    }
    void thumbnailReady(const QString &path)
    {
        const QModelIndex i = index(path);
        if (i.isValid()) emit dataChanged(i, i, {Qt::DecorationRole});
    }
    void refreshIcons()
    {
        const QModelIndex root = index(rootPath());
        const int rows = rowCount(root);
        if (rows > 0) emit dataChanged(index(0, 0, root), index(rows - 1, 0, root), {Qt::DecorationRole});
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (role == Qt::DecorationRole && index.column() == 0 && showThumbnails && thumbnails && !isDir(index)) {
            const QFileInfo fi = fileInfo(index);
            const QString key = fi.absoluteFilePath() + QLatin1Char('|') + QString::number(fi.lastModified().toMSecsSinceEpoch());
            auto it = m_thumbIcons.constFind(key);
            if (it != m_thumbIcons.constEnd()) return *it;
            const QImage img = thumbnails->get(fi.absoluteFilePath(), fi.lastModified(), fi.size());
            if (!img.isNull()) {
                const QIcon icon = framed(img);
                if (m_thumbIcons.size() > 2000) m_thumbIcons.clear();
                m_thumbIcons.insert(key, icon);
                return icon;
            }
        }
        if (role == Qt::DisplayRole && index.column() == 1) {
            if (isDir(index)) return QString();
            return QString::fromStdString(humanSize(quint64(size(index))));
        }
        if (role == Qt::DisplayRole && index.column() == 3)
            return QLocale().toString(lastModified(index), QStringLiteral("d MMM yyyy, HH:mm"));
        if (role == Qt::TextAlignmentRole && index.column() == 1) return QVariant(int(Qt::AlignRight | Qt::AlignVCenter));
        return QFileSystemModel::data(index, role);
    }
    // renaming in place: the same rules as everywhere else in RB-Files (names Windows can use too)
    bool setData(const QModelIndex &index, const QVariant &value, int role) override
    {
        if (role == Qt::EditRole && index.column() == 0) {
            const QString name = value.toString().trimmed();
            if (name == fileName(index)) return false;
            std::string why;
            if (badFileName(name.toStdString(), &why)) {
                QMessageBox::warning(QApplication::activeWindow(), QObject::tr("Rename"),
                                     QObject::tr("“%1” can't be used: %2.").arg(name, QString::fromStdString(why)));
                return false;
            }
            return QFileSystemModel::setData(index, name, role);
        }
        return QFileSystemModel::setData(index, value, role);
    }

private:
    // the picture centred in a square, with a hairline round it so a white picture still has an edge
    static QIcon framed(const QImage &img)
    {
        const int n = Thumbnails::Size;
        QPixmap pm(n, n);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRect r((n - img.width()) / 2, (n - img.height()) / 2, img.width(), img.height());
        QPainterPath clip;
        clip.addRoundedRect(QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
        p.setClipPath(clip);
        p.drawImage(r, img);
        p.setClipping(false);
        p.setPen(QPen(QColor(0, 0, 0, 70), 2));
        p.drawPath(clip);
        p.end();
        return QIcon(pm);
    }
    mutable QHash<QString, QIcon> m_thumbIcons;
};

MainWindow::MainWindow(const QString &theme, QWidget *parent)
    : QMainWindow(parent), m_settings(QStringLiteral("RBIndustries"), QStringLiteral("RB-Files"))
{
    m_themeSetting = theme.isEmpty() ? m_settings.value(QStringLiteral("theme"), QStringLiteral("auto")).toString() : theme;
    setWindowIcon(QIcon(QStringLiteral(":/rb-files.svg")));
    m_palette = &themePalette(m_themeSetting);
    useIconTheme(*m_palette);

    m_model = new FileModel(this);
    m_model->setIconProvider(&m_icons);
    m_thumbs = new Thumbnails(this);
    static_cast<FileModel *>(m_model)->thumbnails = m_thumbs;
    connect(m_thumbs, &Thumbnails::ready, this, [this](const QString &path) { static_cast<FileModel *>(m_model)->thumbnailReady(path); });
    m_model->setReadOnly(false);   // renaming in place
    m_model->setNameFilterDisables(false);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs);

    buildActions();
    buildLayout();
    applyTheme();
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (m_themeSetting == QLatin1String("auto")) applyTheme();
    });
#endif

    m_hidden_a->setChecked(m_settings.value(QStringLiteral("showHidden"), false).toBool());
    if (m_hidden_a->isChecked()) m_model->setFilter(m_model->filter() | QDir::Hidden);
    m_info_a->setChecked(m_settings.value(QStringLiteral("infoPanel"), true).toBool());
    m_info->setVisible(m_info_a->isChecked());
    m_thumbs_a->setChecked(m_settings.value(QStringLiteral("thumbnails"), true).toBool());
    setViewMode(m_settings.value(QStringLiteral("details"), false).toBool());
    if (!restoreGeometry(m_settings.value(QStringLiteral("geometry")).toByteArray())) resize(1100, 680);
}

void MainWindow::buildActions()
{
    auto make = [this](const QString &text, const QKeySequence &key, auto slot) {
        auto *a = new QAction(text, this);
        if (!key.isEmpty()) a->setShortcut(key);
        a->setShortcutContext(Qt::WindowShortcut);
        connect(a, &QAction::triggered, this, slot);
        addAction(a);
        return a;
    };
    m_back_a = make(tr("Back"), QKeySequence::Back, [this] { goBack(); });
    m_forward_a = make(tr("Forward"), QKeySequence::Forward, [this] { goForward(); });
    m_up_a = make(tr("Up a folder"), QKeySequence(Qt::ALT | Qt::Key_Up), [this] { goUp(); });
    m_refresh_a = make(tr("Refresh"), QKeySequence::Refresh, [this] {
        m_icons.clearCache();
        m_sidebar->refresh();
        navigate(m_path, false);
    });
    m_newFolder_a = make(tr("New folder"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N), [this] { newFolder(); });
    m_newFile_a = make(tr("New empty file"), QKeySequence(), [this] { newFile(); });
    m_rename_a = make(tr("Rename"), QKeySequence(Qt::Key_F2), [this] { renameSelected(); });
    m_copy_a = make(tr("Copy"), QKeySequence::Copy, [this] { copySelected(false); });
    m_cut_a = make(tr("Cut"), QKeySequence::Cut, [this] { copySelected(true); });
    m_paste_a = make(tr("Paste"), QKeySequence::Paste, [this] { paste(); });
    m_trash_a = make(tr("Move to the bin"), QKeySequence::Delete, [this] { trashSelected(); });
    m_delete_a = make(tr("Delete for good…"), QKeySequence(Qt::SHIFT | Qt::Key_Delete), [this] { deleteSelected(); });
    m_hidden_a = make(tr("Show hidden files"), QKeySequence(Qt::CTRL | Qt::Key_H), [this] {
        QDir::Filters f = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs;
        if (m_hidden_a->isChecked()) f |= QDir::Hidden;
        m_model->setFilter(f);
        m_settings.setValue(QStringLiteral("showHidden"), m_hidden_a->isChecked());
        updateStatus();
    });
    m_hidden_a->setCheckable(true);
    m_thumbs_a = make(tr("Show picture thumbnails"), QKeySequence(), [this] {
        m_settings.setValue(QStringLiteral("thumbnails"), m_thumbs_a->isChecked());
        updateThumbnailMode();
    });
    m_thumbs_a->setCheckable(true);
    m_icons_a = make(tr("Icons"), QKeySequence(Qt::CTRL | Qt::Key_1), [this] { setViewMode(false); });
    m_details_a = make(tr("Details"), QKeySequence(Qt::CTRL | Qt::Key_2), [this] { setViewMode(true); });
    m_icons_a->setCheckable(true);
    m_details_a->setCheckable(true);
    m_info_a = make(tr("Info panel"), QKeySequence(Qt::Key_F11), [this] {
        m_info->setVisible(m_info_a->isChecked());
        m_settings.setValue(QStringLiteral("infoPanel"), m_info_a->isChecked());
        selectionChanged();
    });
    m_info_a->setCheckable(true);
    m_terminal_a = make(tr("Open RB-Term here"), QKeySequence(Qt::Key_F4), [this] { openTerminal(m_path); });
    m_editPath_a = make(tr("Type a location"), QKeySequence(Qt::CTRL | Qt::Key_L), [this] { m_pathBar->edit(); });
    m_find_a = make(tr("Find in this folder"), QKeySequence::Find, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
    m_copyPath_a = make(tr("Copy location"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C), [this] { copyPath(); });
    m_newWindow_a = make(tr("New window"), QKeySequence::New, [this] {
        auto *w = new MainWindow(m_themeSetting);
        w->setAttribute(Qt::WA_DeleteOnClose);
        w->navigate(m_path);
        w->show();
    });
    m_selectAll_a = make(tr("Select all"), QKeySequence::SelectAll, [this] { view()->selectAll(); });
    m_newTab_a = make(tr("New tab"), QKeySequence(Qt::CTRL | Qt::Key_T), [this] { newTab(m_path); });
    m_closeTab_a = make(tr("Close tab"), QKeySequence(Qt::CTRL | Qt::Key_W), [this] { closeTab(m_tabBar->currentIndex()); });
    m_nextTab_a = make(tr("Next tab"), QKeySequence(Qt::CTRL | Qt::Key_Tab), [this] {
        if (m_tabBar->count() > 1) m_tabBar->setCurrentIndex((m_tabBar->currentIndex() + 1) % m_tabBar->count());
    });
    m_prevTab_a = make(tr("Previous tab"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab), [this] {
        if (m_tabBar->count() > 1) m_tabBar->setCurrentIndex((m_tabBar->currentIndex() + m_tabBar->count() - 1) % m_tabBar->count());
    });
    m_open_a = make(tr("Open"), QKeySequence(), [this] {
        const auto idx = view()->selectionModel()->selectedIndexes();
        for (const QModelIndex &i : idx)
            if (i.column() == 0) activate(i);
    });
#ifdef Q_OS_MACOS
    // the Finder's keys too (Qt's Ctrl is ⌘ on a Mac, and Meta is the Control key)
    m_up_a->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Up), QKeySequence(Qt::ALT | Qt::Key_Up)});
    m_open_a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Down));
    m_trash_a->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Backspace), QKeySequence::Delete});
    m_delete_a->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Backspace));
    m_hidden_a->setShortcuts({QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Period), QKeySequence(Qt::CTRL | Qt::Key_H)});
    m_info_a->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_I), QKeySequence(Qt::Key_F11)});
    m_editPath_a->setShortcuts({QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G), QKeySequence(Qt::CTRL | Qt::Key_L)});
    m_nextTab_a->setShortcuts({QKeySequence(Qt::META | Qt::Key_Tab), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_BracketRight)});
    m_prevTab_a->setShortcuts({QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Backtab), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_BracketLeft)});
#endif
    if (findRbTerm().isEmpty()) m_terminal_a->setText(tr("Open a terminal here"));
    // Backspace goes up, like most file managers, unless you're typing somewhere
    auto *backspace = new QAction(this);
    backspace->setShortcut(QKeySequence(Qt::Key_Backspace));
    connect(backspace, &QAction::triggered, this, [this] { goUp(); });
    addAction(backspace);
}

void MainWindow::buildLayout()
{
    auto *bar = new QToolBar(this);
    bar->setMovable(false);
    bar->setFloatable(false);
    bar->setIconSize(QSize(20, 20));
    bar->setContextMenuPolicy(Qt::PreventContextMenu);
    addToolBar(bar);
    bar->addAction(m_back_a);
    bar->addAction(m_forward_a);
    bar->addAction(m_up_a);
    m_pathBar = new PathBar(this);
    m_pathBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    bar->addWidget(m_pathBar);
    connect(m_pathBar, &PathBar::pathChosen, this, [this](const QString &p) { navigate(p); });
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Find"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(200);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &t) {
        m_model->setNameFilters(t.isEmpty() ? QStringList() : QStringList{QLatin1Char('*') + t + QLatin1Char('*')});
        QTimer::singleShot(150, this, [this] { updateStatus(); });
    });
    bar->addSeparator();
    bar->addWidget(m_search);
    bar->addAction(m_icons_a);
    bar->addAction(m_details_a);
    bar->addAction(m_terminal_a);
    bar->addAction(m_info_a);
    m_menuButton = new QToolButton(this);
    m_menuButton->setPopupMode(QToolButton::InstantPopup);
    m_menuButton->setToolTip(tr("More"));
    auto *menu = new QMenu(m_menuButton);
    menu->addAction(m_newWindow_a);
    menu->addAction(m_newTab_a);
    menu->addAction(m_newFolder_a);
    menu->addAction(m_newFile_a);
    menu->addSeparator();
    menu->addAction(m_hidden_a);
    menu->addAction(m_thumbs_a);
    menu->addAction(m_refresh_a);
    menu->addAction(m_copyPath_a);
    menu->addSeparator();
    auto *themes = menu->addMenu(tr("Colours"));
    for (const auto &[key, label] : {std::pair{"auto", QT_TR_NOOP("Follow the system")}, std::pair{"rose", QT_TR_NOOP("Rose")},
                                     std::pair{"dawn", QT_TR_NOOP("Rose Dawn")}}) {
        auto *a = themes->addAction(tr(label));
        a->setCheckable(true);
        a->setChecked(m_themeSetting == QLatin1String(key));
        const QString k = QString::fromLatin1(key);
        connect(a, &QAction::triggered, this, [this, k, themes, a] {
            m_themeSetting = k;
            m_settings.setValue(QStringLiteral("theme"), k);
            for (QAction *x : themes->actions()) x->setChecked(x == a);
            applyTheme();
        });
    }
    menu->addSeparator();
    auto *updates = menu->addMenu(tr("Updates"));
    updates->addAction(tr("Check for updates now"), this, [this] {
        m_settings.remove(QStringLiteral("updates/dismissed"));
        Updater::instance().check(true);
        statusBar()->showMessage(tr("Looking for a new version…"), 3000);
    });
    auto *autoCheck = updates->addAction(tr("Check once a day"));
    autoCheck->setCheckable(true);
    auto *autoInstall = updates->addAction(tr("Download new versions and install them when RB-Files closes"));
    autoInstall->setCheckable(true);
    connect(updates, &QMenu::aboutToShow, this, [autoCheck, autoInstall] {
        Updater &u = Updater::instance();
        autoCheck->setChecked(u.autoCheck());
        autoInstall->setChecked(u.installOnQuit());
        autoInstall->setVisible(u.canInstall());
    });
    connect(autoCheck, &QAction::toggled, this, [](bool on) { Updater::instance().setAutoCheck(on); });
    connect(autoInstall, &QAction::toggled, this, [](bool on) { Updater::instance().setInstallOnQuit(on); });
    updates->addSeparator();
    updates->addAction(Updater::instance().kindText())->setEnabled(false);
    menu->addAction(tr("About RB-Files"), this, [this] {
        QMessageBox::about(this, tr("About RB-Files"),
                           tr("<h3>RB-Files %1</h3><p>A file manager for Linux, Windows, macOS and RBI OS, in E_DX Rose. It checks "
                              ".rbicrate files as you select them and opens RB-Term where you are.</p>"
                              "<p>MIT licensed. Made by Maddie/Matta (E_DX) for RBIndustries.<br>"
                              "<a href='https://files.etworks.xyz/'>files.etworks.xyz</a></p>")
                               .arg(QCoreApplication::applicationVersion()));
    });
    m_menuButton->setMenu(menu);
    bar->addWidget(m_menuButton);

    m_sidebar = new Sidebar(this);
    connect(m_sidebar, &Sidebar::placeChosen, this, [this](const QString &p) { navigate(p); });
    connect(m_sidebar, &Sidebar::openInNewTab, this, [this](const QString &p) { newTab(p); });

    m_iconView = new QListView(this);
    m_iconView->setViewMode(QListView::IconMode);
    m_iconView->setResizeMode(QListView::Adjust);
    m_iconView->setMovement(QListView::Static);
    m_iconView->setIconSize(QSize(48, 48));
    m_iconView->setGridSize(QSize(118, 104));   // room for two lines of name
    m_iconView->setWordWrap(true);
    m_iconView->setTextElideMode(Qt::ElideMiddle);
    m_iconView->setSpacing(4);

    m_detailView = new QTreeView(this);
    m_detailView->setRootIsDecorated(false);
    m_detailView->setItemsExpandable(false);
    m_detailView->setSortingEnabled(true);
    m_detailView->sortByColumn(0, Qt::AscendingOrder);
    m_detailView->setIconSize(QSize(22, 22));
    m_detailView->setUniformRowHeights(true);
    m_detailView->setAllColumnsShowFocus(true);

    m_views = new QStackedWidget(this);
    for (QAbstractItemView *v : {static_cast<QAbstractItemView *>(m_iconView), static_cast<QAbstractItemView *>(m_detailView)}) {
        v->setObjectName(QStringLiteral("files"));
        v->setModel(m_model);
        v->setSelectionMode(QAbstractItemView::ExtendedSelection);
        v->setEditTriggers(QAbstractItemView::EditKeyPressed);
        v->setContextMenuPolicy(Qt::CustomContextMenu);
        v->setDragEnabled(true);
        v->setAcceptDrops(true);
        v->setDropIndicatorShown(true);
        v->setDragDropMode(QAbstractItemView::DragDrop);
        v->viewport()->installEventFilter(this);
        v->installEventFilter(this);
        connect(v, &QAbstractItemView::activated, this, [this](const QModelIndex &i) { activate(i); });
        connect(v, &QWidget::customContextMenuRequested, this, [this](const QPoint &p) { contextMenu(p); });
        connect(v->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { selectionChanged(); });
        m_views->addWidget(v);
    }
    m_detailView->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_detailView->header()->setStretchLastSection(false);
    m_detailView->header()->resizeSection(1, 90);
    m_detailView->header()->resizeSection(2, 170);
    m_detailView->header()->resizeSection(3, 150);

    m_info = new InfoPanel(&m_icons, this);
    connect(m_info, &InfoPanel::runInTerminal, this, [this](const QString &f) { runScript(f); });
    connect(m_info, &InfoPanel::openWith, this, [this](const QString &prog, const QString &f) { openWith(prog, f); });

    // the tab bar sits over the folder view; with one tab it hides itself
    m_tabBar = new QTabBar(this);
    m_tabBar->setObjectName(QStringLiteral("tabs"));
    m_tabBar->setTabsClosable(true);
    m_tabBar->setMovable(true);
    m_tabBar->setExpanding(false);
    m_tabBar->setAutoHide(true);
    m_tabBar->setDocumentMode(true);
    m_tabBar->setDrawBase(false);
    m_tabBar->setElideMode(Qt::ElideMiddle);
    connect(m_tabBar, &QTabBar::currentChanged, this, [this](int i) { switchToTab(i); });
    connect(m_tabBar, &QTabBar::tabCloseRequested, this, [this](int i) { closeTab(i); });
    connect(m_tabBar, &QTabBar::tabMoved, this, [this](int from, int to) {
        m_tabs.move(from, to);
        m_tab = m_tabBar->currentIndex();
    });
    auto *middle = new QWidget(this);
    auto *middleLayout = new QVBoxLayout(middle);
    middleLayout->setContentsMargins(0, 0, 0, 0);
    middleLayout->setSpacing(4);
    // "RB-Files 0.1.20 is ready": a quiet strip above the files, never a pop-up
    m_updateBanner = new QFrame(this);
    m_updateBanner->setObjectName(QStringLiteral("updateBanner"));
    auto *bannerLayout = new QHBoxLayout(m_updateBanner);
    bannerLayout->setContentsMargins(12, 6, 6, 6);
    m_updateText = new QLabel(m_updateBanner);
    m_updateText->setWordWrap(true);
    m_updateNow = new QPushButton(m_updateBanner);
    m_updateNow->setObjectName(QStringLiteral("updatePrimary"));
    m_updateNotes = new QPushButton(tr("What's new"), m_updateBanner);
    auto *dismiss = new QPushButton(QStringLiteral("✕"), m_updateBanner);
    dismiss->setToolTip(tr("Hide this until RB-Files opens again"));
    bannerLayout->addWidget(m_updateText, 1);
    bannerLayout->addWidget(m_updateNotes);
    bannerLayout->addWidget(m_updateNow);
    bannerLayout->addWidget(dismiss);
    connect(dismiss, &QPushButton::clicked, this, [this] {
        m_settings.setValue(QStringLiteral("updates/dismissed"), Updater::instance().release().version);   // until the next version
        updateBanner();
    });
    connect(m_updateNotes, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(Updater::instance().release().url)); });
    connect(m_updateNow, &QPushButton::clicked, this, [this] {
        Updater &u = Updater::instance();
        if (u.state() == Updater::State::Ready) {
            u.install(true);
        } else if (u.kind() == InstallKind::PackageManager) {
            openTerminal(QDir::homePath(), QStringLiteral("sudo pacman -Syu"));
        } else if (u.canInstall()) {
            u.download();
        } else {
            QDesktopServices::openUrl(QUrl(u.release().url));
        }
    });
    connect(&Updater::instance(), &Updater::changed, this, [this] { updateBanner(); });
    m_updateBanner->hide();
    middleLayout->addWidget(m_updateBanner);
    middleLayout->addWidget(m_tabBar);
    middleLayout->addWidget(m_views, 1);

    auto *split = new QSplitter(this);
    split->addWidget(m_sidebar);
    split->addWidget(middle);
    split->addWidget(m_info);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    split->setStretchFactor(2, 0);
    split->setSizes({200, 640, 280});
    split->setChildrenCollapsible(false);
    split->setHandleWidth(8);
    auto *central = new QWidget(this);
    auto *lay = new QVBoxLayout(central);
    lay->setContentsMargins(6, 0, 8, 0);
    lay->addWidget(split);
    setCentralWidget(central);

    m_status = new QLabel(this);
    m_free = new QLabel(this);
    statusBar()->addWidget(m_status, 1);
    statusBar()->addPermanentWidget(m_free);
    statusBar()->setSizeGripEnabled(false);

    connect(m_model, &QFileSystemModel::directoryLoaded, this, [this](const QString &p) {
        if (QDir::cleanPath(p) == QDir::cleanPath(m_path)) updateStatus();
    });
    connect(m_model, &QFileSystemModel::fileRenamed, this, [this](const QString &, const QString &, const QString &newName) {
        selectName(newName);
    });
}

void MainWindow::applyTheme()
{
    m_palette = &themePalette(m_themeSetting);
    useIconTheme(*m_palette);
    applyQtPalette(*m_palette);
    qApp->setStyleSheet(styleSheetFor(*m_palette));
    m_icons.clearCache();
    m_back_a->setIcon(glyphIcon(QStringLiteral("back"), *m_palette));
    m_forward_a->setIcon(glyphIcon(QStringLiteral("forward"), *m_palette));
    m_up_a->setIcon(glyphIcon(QStringLiteral("up"), *m_palette));
    m_refresh_a->setIcon(glyphIcon(QStringLiteral("refresh"), *m_palette));
    m_icons_a->setIcon(glyphIcon(QStringLiteral("grid"), *m_palette));
    m_details_a->setIcon(glyphIcon(QStringLiteral("list"), *m_palette));
    m_terminal_a->setIcon(glyphIcon(QStringLiteral("terminal"), *m_palette));
    m_info_a->setIcon(glyphIcon(QStringLiteral("info"), *m_palette));
    m_newFolder_a->setIcon(glyphIcon(QStringLiteral("new-folder"), *m_palette));
    m_hidden_a->setIcon(glyphIcon(QStringLiteral("hidden"), *m_palette));
    m_trash_a->setIcon(glyphIcon(QStringLiteral("trash"), *m_palette));
    if (!m_searchIcon) m_searchIcon = m_search->addAction(QIcon(), QLineEdit::LeadingPosition);
    m_searchIcon->setIcon(glyphIcon(QStringLiteral("search"), *m_palette));
    m_menuButton->setIcon(glyphIcon(QStringLiteral("menu"), *m_palette));
    m_sidebar->refresh();
    if (!m_path.isEmpty()) {
        m_sidebar->showPath(m_path);
        m_iconView->viewport()->update();
        m_detailView->viewport()->update();
        selectionChanged();
    }
}

void MainWindow::setViewMode(bool details)
{
    m_views->setCurrentIndex(details ? 1 : 0);
    m_icons_a->setChecked(!details);
    m_details_a->setChecked(details);
    m_settings.setValue(QStringLiteral("details"), details);
    updateThumbnailMode();
    selectionChanged();
}

void MainWindow::updateThumbnailMode()
{
    auto *fm = static_cast<FileModel *>(m_model);
    const bool on = m_views->currentIndex() == 0 && m_thumbs_a && m_thumbs_a->isChecked();
    if (fm->showThumbnails == on) return;
    fm->showThumbnails = on;
    fm->refreshIcons();
}

QAbstractItemView *MainWindow::view() const
{
    return m_views->currentIndex() == 1 ? static_cast<QAbstractItemView *>(m_detailView) : m_iconView;
}

void MainWindow::navigate(const QString &target, bool remember)
{
    QString path = QDir::cleanPath(QFileInfo(target).absoluteFilePath());
    if (!QFileInfo(path).isDir()) {
        // a file: open its folder and select it
        if (QFileInfo(path).exists()) {
            navigate(QFileInfo(path).absolutePath(), remember);
            selectName(QFileInfo(path).fileName());
            return;
        }
        statusBar()->showMessage(tr("%1 isn't there").arg(QDir::toNativeSeparators(path)), 4000);
        return;
    }
    if (!QFileInfo(path).isReadable()) {
        statusBar()->showMessage(tr("You can't open %1").arg(QDir::toNativeSeparators(path)), 4000);
        return;
    }
    if (remember && !m_path.isEmpty() && m_path != path) {
        m_back << m_path;
        m_forward.clear();
    }
    if (m_path != path) static_cast<FileModel *>(m_model)->forgetThumbnails();
    m_path = path;
    m_search->blockSignals(true);
    m_search->clear();
    m_search->blockSignals(false);
    m_model->setNameFilters({});
    const QModelIndex root = m_model->setRootPath(path);
    m_iconView->setRootIndex(root);
    m_detailView->setRootIndex(root);
    m_pathBar->setPath(path);
    m_sidebar->showPath(path);
    const QString title = path == QDir::cleanPath(QDir::homePath()) ? tr("Home") : QFileInfo(path).fileName();
    setWindowTitle((title.isEmpty() ? QDir::toNativeSeparators(path) : title) + QStringLiteral(" — RB-Files"));
    m_back_a->setEnabled(!m_back.isEmpty());
    m_forward_a->setEnabled(!m_forward.isEmpty());
    m_up_a->setEnabled(!QDir(path).isRoot());
    const QStorageInfo vol(path);
    m_free->setText(vol.isValid() ? tr("%1 free").arg(QString::fromStdString(humanSize(quint64(vol.bytesAvailable())))) : QString());
    updateStatus();
    selectionChanged();
    syncTab();
    view()->setFocus();
}

void MainWindow::selectName(const QString &name)
{
    const QString full = QDir(m_path).filePath(name);
    // the model may not have loaded it yet: try now and again shortly
    auto pick = [this, full] {
        const QModelIndex i = m_model->index(full);
        if (!i.isValid()) return false;
        for (QAbstractItemView *v : {static_cast<QAbstractItemView *>(m_iconView), static_cast<QAbstractItemView *>(m_detailView)}) {
            v->selectionModel()->setCurrentIndex(i, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            v->scrollTo(i);
        }
        return true;
    };
    if (!pick()) QTimer::singleShot(300, this, [pick] { pick(); });
}

QList<QFileInfo> MainWindow::selected() const
{
    QList<QFileInfo> out;
    for (const QModelIndex &i : view()->selectionModel()->selectedIndexes())
        if (i.column() == 0) out << m_model->fileInfo(i);
    return out;
}

QStringList MainWindow::selectedPaths() const
{
    QStringList out;
    for (const QFileInfo &f : selected()) out << f.absoluteFilePath();
    return out;
}

void MainWindow::selectionChanged()
{
    const auto sel = selected();
    const bool any = !sel.isEmpty();
    m_rename_a->setEnabled(sel.size() == 1);
    m_copy_a->setEnabled(any);
    m_cut_a->setEnabled(any);
    m_trash_a->setEnabled(any);
    m_delete_a->setEnabled(any);
    m_open_a->setEnabled(any);
    if (!m_info->isHidden() && !m_path.isEmpty()) m_info->showFiles(sel, m_path);   // isHidden: works before the window shows
    updateStatus();
}

void MainWindow::updateStatus()
{
    if (m_path.isEmpty()) return;
    const QModelIndex root = m_model->index(m_path);
    const int n = m_model->rowCount(root);
    int dirs = 0;
    for (int r = 0; r < n; ++r)
        if (m_model->isDir(m_model->index(r, 0, root))) ++dirs;
    QString text = tr("%n folders", nullptr, dirs) + QStringLiteral(", ") + tr("%n files", nullptr, n - dirs);
    const auto sel = selected();
    if (!sel.isEmpty()) {
        qint64 bytes = 0;
        for (const QFileInfo &f : sel)
            if (!f.isDir()) bytes += f.size();
        text += QStringLiteral(" · ") + tr("%n selected", nullptr, int(sel.size()));
        if (bytes) text += QStringLiteral(" (") + QString::fromStdString(humanSize(quint64(bytes))) + QLatin1Char(')');
    }
    if (!m_search->text().isEmpty()) text += QStringLiteral(" · ") + tr("matching “%1”").arg(m_search->text());
    m_status->setText(text);
}

void MainWindow::activate(const QModelIndex &index)
{
    const QFileInfo f = m_model->fileInfo(index);
    if (f.isDir()) navigate(f.absoluteFilePath());
    else openFile(f.absoluteFilePath());
}

void MainWindow::openFile(const QString &path)
{
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        statusBar()->showMessage(tr("Nothing on this computer opens %1").arg(QFileInfo(path).fileName()), 5000);
}

void MainWindow::contextMenu(const QPoint &pos)
{
    QAbstractItemView *v = view();
    const QModelIndex at = v->indexAt(pos);
    if (at.isValid() && !v->selectionModel()->isSelected(at))
        v->selectionModel()->setCurrentIndex(at, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    if (!at.isValid()) v->clearSelection();
    const auto sel = selected();

    QMenu menu(this);
    if (sel.isEmpty()) {
        menu.addAction(m_newFolder_a);
        menu.addAction(m_newFile_a);
        menu.addAction(m_paste_a);
        menu.addSeparator();
        menu.addAction(m_terminal_a);
        menu.addAction(m_selectAll_a);
        menu.addAction(m_hidden_a);
        menu.addAction(m_copyPath_a);
    } else {
        menu.addAction(m_open_a);
        if (sel.size() == 1) {
            const QFileInfo f = sel.first();
            const QString lower = f.fileName().toLower();
            if (f.isDir()) {
                menu.addAction(m_terminal_a->text(), this, [this, f] { openTerminal(f.absoluteFilePath()); });
                const bool pinned = m_sidebar->isPinned(f.absoluteFilePath());
                menu.addAction(pinned ? tr("Unpin from the sidebar") : tr("Pin to the sidebar"), this, [this, f, pinned] {
                    m_sidebar->setPinned(f.absoluteFilePath(), !pinned);
                    m_sidebar->showPath(m_path);
                });
                menu.addAction(tr("Open in a new tab"), this, [this, f] { newTab(f.absoluteFilePath()); });
                menu.addAction(tr("Open in a new window"), this, [this, f] {
                    auto *w = new MainWindow(m_themeSetting);
                    w->setAttribute(Qt::WA_DeleteOnClose);
                    w->navigate(f.absoluteFilePath());
                    w->show();
                });
            }
            if (lower.endsWith(QLatin1String(".rbis")))
                menu.addAction(tr("Run in RB-Term"), this, [this, f] { runScript(f.absoluteFilePath()); });
            if (fileops::canUnpack(f.fileName()))
                menu.addAction(lower.endsWith(QLatin1String(".rbicrate")) ? tr("Unpack here (checked first)") : tr("Extract here"), this, [this, f] {
                    const auto r = fileops::unpackHere(f.absoluteFilePath(), this);
                    report(r.failed, tr("Unpacking"));
                    afterOperation(r.created);
                });
            if (lower.endsWith(QLatin1String(".rbicrate")) && !QStandardPaths::findExecutable(QStringLiteral("rbicrate")).isEmpty())
                menu.addAction(tr("Open in RBI Crate"), this, [this, f] { openWith(QStringLiteral("rbicrate"), f.absoluteFilePath()); });
            if ((lower.endsWith(QLatin1String(".quill.json")) || lower.endsWith(QLatin1String(".docx"))) &&
                !QStandardPaths::findExecutable(QStringLiteral("edx-quill")).isEmpty())
                menu.addAction(tr("Open in EDX Quill"), this, [this, f] { openWith(QStringLiteral("edx-quill"), f.absoluteFilePath()); });
        }
        menu.addSeparator();
        menu.addAction(m_cut_a);
        menu.addAction(m_copy_a);
        menu.addAction(m_paste_a);
        menu.addAction(m_rename_a);
        menu.addAction(m_copyPath_a);
        menu.addSeparator();
        menu.addAction(m_trash_a);
        menu.addAction(m_delete_a);
    }
    const QMimeData *clip = QApplication::clipboard()->mimeData();
    m_paste_a->setEnabled(clip && clip->hasUrls());
    menu.exec(v->viewport()->mapToGlobal(pos));
}

void MainWindow::goBack()
{
    if (m_back.isEmpty()) return;
    m_forward.prepend(m_path);
    const QString to = m_back.takeLast();
    const QString from = m_path;
    navigate(to, false);
    m_forward_a->setEnabled(true);
    selectName(QFileInfo(from).fileName());
}

void MainWindow::goForward()
{
    if (m_forward.isEmpty()) return;
    m_back << m_path;
    navigate(m_forward.takeFirst(), false);
    m_back_a->setEnabled(true);
}

void MainWindow::goUp()
{
    QDir d(m_path);
    if (d.isRoot()) return;
    const QString from = QFileInfo(m_path).fileName();
    d.cdUp();
    navigate(d.absolutePath());
    selectName(from);
}

void MainWindow::newFolder()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New folder"), tr("Name:"), QLineEdit::Normal, tr("New folder"), &ok);
    if (!ok) return;
    QString why;
    const QString made = fileops::newFolder(m_path, name.trimmed(), &why);
    if (made.isEmpty()) QMessageBox::warning(this, tr("New folder"), tr("Couldn't make it: %1.").arg(why));
    else selectName(QFileInfo(made).fileName());
}

void MainWindow::newFile()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New empty file"), tr("Name:"), QLineEdit::Normal, tr("New file.txt"), &ok);
    if (!ok) return;
    QString why;
    const QString made = fileops::newFile(m_path, name.trimmed(), &why);
    if (made.isEmpty()) QMessageBox::warning(this, tr("New empty file"), tr("Couldn't make it: %1.").arg(why));
    else selectName(QFileInfo(made).fileName());
}

void MainWindow::renameSelected()
{
    const auto idx = view()->selectionModel()->selectedIndexes();
    for (const QModelIndex &i : idx) {
        if (i.column() == 0) {
            view()->setCurrentIndex(i);
            view()->edit(i);
            return;
        }
    }
}

void MainWindow::copySelected(bool cut)
{
    const QStringList paths = selectedPaths();
    if (paths.isEmpty()) return;
    auto *data = new QMimeData;
    QList<QUrl> urls;
    QByteArray gnome = cut ? "cut" : "copy";
    for (const QString &p : paths) {
        urls << QUrl::fromLocalFile(p);
        gnome += '\n' + QUrl::fromLocalFile(p).toEncoded();
    }
    data->setUrls(urls);
    data->setText(QDir::toNativeSeparators(paths.join(QLatin1Char('\n'))));
    data->setData(QStringLiteral("x-special/gnome-copied-files"), gnome);   // GNOME and others
    data->setData(QStringLiteral("application/x-kde-cutselection"), cut ? "1" : "0");   // Dolphin
    QApplication::clipboard()->setMimeData(data);
    statusBar()->showMessage(cut ? tr("%n cut: paste to move them", nullptr, int(paths.size()))
                                 : tr("%n copied", nullptr, int(paths.size())), 3000);
}

void MainWindow::paste()
{
    const QMimeData *data = QApplication::clipboard()->mimeData();
    if (!data || !data->hasUrls()) return;
    QStringList sources;
    for (const QUrl &u : data->urls())
        if (u.isLocalFile()) sources << u.toLocalFile();
    if (sources.isEmpty()) return;
    const bool cut = data->data(QStringLiteral("application/x-kde-cutselection")) == "1" ||
                     data->data(QStringLiteral("x-special/gnome-copied-files")).startsWith("cut");
    const auto r = fileops::copyOrMove(sources, m_path, cut, this);
    if (cut && r.failed.isEmpty()) QApplication::clipboard()->clear();
    report(r.failed, cut ? tr("Moving") : tr("Copying"));
    afterOperation(r.created);
}

void MainWindow::trashSelected()
{
    const QStringList paths = selectedPaths();
    if (paths.isEmpty()) return;
    const auto r = fileops::moveToTrash(paths, this);
    report(r.failed, tr("Moving to the bin"));
    if (r.failed.isEmpty()) statusBar()->showMessage(tr("%n moved to the bin", nullptr, int(paths.size())), 3000);
    m_sidebar->refresh();
    m_sidebar->showPath(m_path);
}

void MainWindow::deleteSelected()
{
    const QStringList paths = selectedPaths();
    if (paths.isEmpty()) return;
    const QString what = paths.size() == 1 ? QStringLiteral("“%1”").arg(QFileInfo(paths.first()).fileName())
                                           : tr("these %n items", nullptr, int(paths.size()));
    if (QMessageBox::warning(this, tr("Delete for good"),
                             tr("Delete %1 for good? It won't go in the bin, and it can't be undone.").arg(what),
                             QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    const auto r = fileops::removeForever(paths, this);
    report(r.failed, tr("Deleting"));
}

void MainWindow::copyPath()
{
    QStringList paths = selectedPaths();
    if (paths.isEmpty()) paths << m_path;
    for (QString &p : paths) p = QDir::toNativeSeparators(p);
    QApplication::clipboard()->setText(paths.join(QLatin1Char('\n')));
    statusBar()->showMessage(tr("Copied the location"), 2000);
}

static QString findRbTerm()
{
    const QString here = QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    for (const QString &p : {here + QStringLiteral("/rb-term.exe"), here + QStringLiteral("/../RB-Term/rb-term.exe")})
        if (QFileInfo(p).isExecutable()) return QFileInfo(p).absoluteFilePath();
#else
    if (QFileInfo(here + QStringLiteral("/rb-term")).isExecutable()) return here + QStringLiteral("/rb-term");
#endif
    return QStandardPaths::findExecutable(QStringLiteral("rb-term"));
}

void MainWindow::openTerminal(const QString &folder, const QString &command)
{
    const QString rbterm = findRbTerm();
    bool ok = false;
    if (!rbterm.isEmpty()) {
        QStringList args{QStringLiteral("--workdir"), folder};
        if (!command.isEmpty()) args << QStringLiteral("--") << QProcess::splitCommand(command);
        ok = QProcess::startDetached(rbterm, args, folder);
    } else {
        // no RB-Term: the system's terminal
#if defined(Q_OS_MACOS)
        if (command.isEmpty()) {
            ok = QProcess::startDetached(QStringLiteral("/usr/bin/open"), {QStringLiteral("-a"), QStringLiteral("Terminal"), folder});
        } else {
            // Terminal runs the command in a new window, in the folder
            auto quoted = [](QString s) {
                return QLatin1Char('\'') + s.replace(QLatin1Char('\''), QStringLiteral("'\\''")) + QLatin1Char('\'');
            };
            QString line = QStringLiteral("cd %1 && %2").arg(quoted(folder), command);
            line.replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('"'), QStringLiteral("\\\""));
            ok = QProcess::startDetached(QStringLiteral("/usr/bin/osascript"),
                                         {QStringLiteral("-e"), QStringLiteral("tell application \"Terminal\" to do script \"%1\"").arg(line),
                                          QStringLiteral("-e"), QStringLiteral("tell application \"Terminal\" to activate")});
        }
#elif defined(Q_OS_WIN)
        ok = QProcess::startDetached(QStringLiteral("wt.exe"), {QStringLiteral("-d"), QDir::toNativeSeparators(folder)}, folder) ||
             QProcess::startDetached(QStringLiteral("cmd.exe"), {QStringLiteral("/c"), QStringLiteral("start"), QStringLiteral("cmd.exe")}, folder);
#else
        for (const QString &t : {qEnvironmentVariable("TERMINAL"), QStringLiteral("konsole"), QStringLiteral("gnome-terminal"),
                                 QStringLiteral("x-terminal-emulator"), QStringLiteral("xterm")}) {
            if (!t.isEmpty() && !QStandardPaths::findExecutable(t).isEmpty() && QProcess::startDetached(t, {}, folder)) {
                ok = true;
                break;
            }
        }
#endif
    }
    if (!ok) statusBar()->showMessage(tr("Couldn't start a terminal. Install RB-Term: term.etworks.xyz"), 6000);
}

void MainWindow::runScript(const QString &file)
{
    openTerminal(QFileInfo(file).absolutePath(), QStringLiteral("rbis \"%1\"").arg(QFileInfo(file).absoluteFilePath()));
}

void MainWindow::openWith(const QString &program, const QString &file)
{
    if (!QProcess::startDetached(program, {file}, QFileInfo(file).absolutePath()))
        statusBar()->showMessage(tr("Couldn't start %1").arg(program), 5000);
}

void MainWindow::report(const QStringList &failed, const QString &what)
{
    if (failed.isEmpty()) return;
    QMessageBox box(QMessageBox::Warning, what, tr("%n couldn't be done:", nullptr, int(failed.size())), QMessageBox::Ok, this);
    box.setDetailedText(failed.join(QLatin1Char('\n')));
    box.setInformativeText(failed.mid(0, 5).join(QLatin1Char('\n')));
    box.exec();
}

void MainWindow::afterOperation(const QStringList &created)
{
    if (created.isEmpty()) return;
    // select what arrived here
    const QString first = created.first();
    if (QDir::cleanPath(QFileInfo(first).absolutePath()) == QDir::cleanPath(m_path)) selectName(QFileInfo(first).fileName());
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    const bool isViewport = watched == m_iconView->viewport() || watched == m_detailView->viewport();
    if (isViewport && (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove)) {
        auto *e = static_cast<QDropEvent *>(event);
        if (!e->mimeData()->hasUrls()) return false;
        e->setDropAction((e->modifiers() & Qt::ControlModifier) ? Qt::CopyAction : Qt::MoveAction);
        e->accept();
        return true;
    }
    if (isViewport && event->type() == QEvent::Drop) {
        auto *e = static_cast<QDropEvent *>(event);
        if (!e->mimeData()->hasUrls()) return false;
        QString dest = m_path;
        const QModelIndex at = view()->indexAt(e->position().toPoint());
        if (at.isValid() && m_model->isDir(at)) dest = m_model->filePath(at);
        QStringList sources;
        for (const QUrl &u : e->mimeData()->urls())
            if (u.isLocalFile() && QDir::cleanPath(u.toLocalFile()) != QDir::cleanPath(dest)) sources << u.toLocalFile();
        bool move = !(e->modifiers() & Qt::ControlModifier);
        // across drives, a drop copies (as other file managers do) unless Shift asks for a move
        if (move && !sources.isEmpty() && QStorageInfo(sources.first()).rootPath() != QStorageInfo(dest).rootPath() &&
            !(e->modifiers() & Qt::ShiftModifier))
            move = false;
        e->setDropAction(move ? Qt::MoveAction : Qt::CopyAction);
        e->accept();
        if (!sources.isEmpty()) {
            QTimer::singleShot(0, this, [this, sources, dest, move] {
                const auto r = fileops::copyOrMove(sources, dest, move, this);
                report(r.failed, move ? tr("Moving") : tr("Copying"));
                afterOperation(r.created);
            });
        }
        return true;
    }
    // the middle button on a folder opens it in a new tab
    if (isViewport && event->type() == QEvent::MouseButtonRelease) {
        auto *m = static_cast<QMouseEvent *>(event);
        if (m->button() == Qt::MiddleButton) {
            const QModelIndex at = view()->indexAt(m->position().toPoint());
            if (at.isValid() && m_model->isDir(at)) {
                newTab(m_model->filePath(at));
                return true;
            }
        }
    }
    // Enter opens; in the details view the model's own keys would otherwise expand nothing
    if ((watched == m_iconView || watched == m_detailView) && event->type() == QEvent::KeyPress) {
        auto *k = static_cast<QKeyEvent *>(event);
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            m_open_a->trigger();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::syncTab()
{
    if (m_switching) return;
    if (m_tabs.isEmpty()) {   // the first folder opens the first tab
        m_switching = true;
        m_tabs.append(Tab{});
        m_tab = m_tabBar->addTab(QString());
        m_tabBar->setCurrentIndex(m_tab);
        m_switching = false;
    }
    Tab &t = m_tabs[m_tab];
    t.path = m_path;
    t.back = m_back;
    t.forward = m_forward;
    const QString name = m_path == QDir::cleanPath(QDir::homePath()) ? tr("Home") : QFileInfo(m_path).fileName();
    m_tabBar->setTabText(m_tab, name.isEmpty() ? QDir::toNativeSeparators(m_path) : name);
    m_tabBar->setTabToolTip(m_tab, QDir::toNativeSeparators(m_path));
    m_tabBar->setTabIcon(m_tab, QIcon::fromTheme(IconProvider::folderIconName(m_path)));
}

void MainWindow::newTab(const QString &path)
{
    if (m_tabs.isEmpty()) {
        navigate(path);
        return;
    }
    m_switching = true;
    m_tabs.append(Tab{path, {}, {}});
    const int i = m_tabBar->addTab(QFileInfo(path).fileName());
    m_switching = false;
    m_tabBar->setCurrentIndex(i);   // switchToTab does the rest
}

void MainWindow::switchToTab(int index)
{
    if (m_switching || index < 0 || index >= m_tabs.size()) return;
    m_tab = index;
    const Tab t = m_tabs[index];
    m_back = t.back;
    m_forward = t.forward;
    navigate(t.path, false);
}

void MainWindow::closeTab(int index)
{
    if (m_tabs.size() <= 1 || index < 0 || index >= m_tabs.size()) return;
    m_switching = true;
    m_tabs.removeAt(index);
    m_tabBar->removeTab(index);
    m_switching = false;
    switchToTab(m_tabBar->currentIndex());
}

bool MainWindow::restoreTabs()
{
    const QStringList saved = m_settings.value(QStringLiteral("tabs")).toStringList();
    QStringList paths;
    for (const QString &p : saved)
        if (QFileInfo(p).isDir()) paths << p;
    if (paths.isEmpty()) return false;
    navigate(paths.first());
    for (int i = 1; i < paths.size(); ++i) newTab(paths[i]);
    const int current = std::clamp(m_settings.value(QStringLiteral("currentTab"), 0).toInt(), 0, int(paths.size()) - 1);
    m_tabBar->setCurrentIndex(current);
    return true;
}

void MainWindow::updateBanner()
{
    Updater &u = Updater::instance();
    const QString v = u.release().version;
    QString text, button;
    switch (u.state()) {
    case Updater::State::Available:
        if (u.kind() == InstallKind::PackageManager) {
            text = tr("<b>RB-Files %1 is out.</b> Your package manager installs it with the rest of your updates.").arg(v);
            button = tr("Update now");
        } else if (u.canInstall()) {
            text = tr("<b>RB-Files %1 is out.</b>").arg(v);
            button = tr("Download it");
        } else {
            text = tr("<b>RB-Files %1 is out.</b> Get it from the releases page.").arg(v);
            button = tr("Open the download");
        }
        break;
    case Updater::State::Downloading:
        text = tr("Downloading RB-Files %1…").arg(v);
        break;
    case Updater::State::Ready:
        text = u.installOnQuit() ? tr("<b>RB-Files %1 is ready.</b> It installs when you close RB-Files.").arg(v)
                                 : tr("<b>RB-Files %1 is ready</b> to install.").arg(v);
        button = tr("Restart and update");
        break;
    case Updater::State::UpToDate:
        statusBar()->showMessage(tr("RB-Files %1 is the newest version.").arg(QCoreApplication::applicationVersion()), 5000);
        break;
    case Updater::State::Failed:
        statusBar()->showMessage(tr("Updates: %1").arg(u.error()), 8000);
        break;
    default:
        break;
    }
    m_updateText->setText(text);
    m_updateNow->setText(button);
    m_updateNow->setVisible(!button.isEmpty());
    const bool dismissed = !v.isEmpty() && m_settings.value(QStringLiteral("updates/dismissed")).toString() == v;
    m_updateBanner->setVisible(!text.isEmpty() && !dismissed);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    QStringList paths;
    for (const Tab &t : m_tabs) paths << t.path;
    m_settings.setValue(QStringLiteral("tabs"), paths);
    m_settings.setValue(QStringLiteral("currentTab"), m_tabBar->currentIndex());
    m_settings.setValue(QStringLiteral("geometry"), saveGeometry());
    QMainWindow::closeEvent(e);
}

} // namespace rbfiles
