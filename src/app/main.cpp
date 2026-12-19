// RB-Files: a file manager for Linux, Windows, macOS and RBI OS, in E_DX Rose. (MIT)
#include "mainwindow.h"
#include "updater.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QStyleFactory>
#include <QSvgRenderer>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QAction>
#include <QFileOpenEvent>

#include <cstdio>

#ifndef RBFILES_VERSION
#define RBFILES_VERSION "dev"
#endif

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("RB-Files"));
    QApplication::setOrganizationName(QStringLiteral("RBIndustries"));
    QApplication::setOrganizationDomain(QStringLiteral("etworks.xyz"));
    QApplication::setApplicationVersion(QStringLiteral(RBFILES_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("rb-files"));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
#ifndef Q_OS_MACOS
    // on a Mac the Dock uses the app bundle's icon, which has the Mac's own margins
    {
        QIcon icon;
        QSvgRenderer svg(QStringLiteral(":/rb-files.svg"));
        for (int size : {16, 24, 32, 48, 64, 128, 256}) {
            QPixmap pm(size, size);
            pm.fill(Qt::transparent);
            QPainter painter(&pm);
            svg.render(&painter);
            painter.end();
            icon.addPixmap(pm);
        }
        QApplication::setWindowIcon(icon);
    }
#endif

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("RB-Files: a file manager for Linux, Windows, macOS and RBI OS, in E_DX Rose."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption themeOpt(QStringLiteral("theme"), QStringLiteral("rose, dawn or auto."), QStringLiteral("theme"));
    QCommandLineOption selectOpt(QStringLiteral("select"), QStringLiteral("Select this file in the folder."), QStringLiteral("name"));
    QCommandLineOption detailsOpt(QStringLiteral("details"), QStringLiteral("Start in the details view."));
    QCommandLineOption shotOpt(QStringLiteral("screenshot"), QStringLiteral("Save a picture of the window and exit (for tests)."), QStringLiteral("file"));
    QCommandLineOption shotAfterOpt(QStringLiteral("screenshot-after"), QStringLiteral("Milliseconds to wait before --screenshot."), QStringLiteral("ms"), QStringLiteral("2000"));
    QCommandLineOption sizeOpt(QStringLiteral("size"), QStringLiteral("Window size, such as 1100x680."), QStringLiteral("WxH"));
    QCommandLineOption feedOpt(QStringLiteral("update-feed"), QStringLiteral("Where to look for new versions (a GitHub release as JSON; for tests)."), QStringLiteral("url"));
    QCommandLineOption checkOpt(QStringLiteral("check-updates"), QStringLiteral("Look for a new version without opening a window, download it if this copy can install it, and say what happened."));
    QCommandLineOption installOpt(QStringLiteral("install-update"), QStringLiteral("With --check-updates: install what was downloaded."));
    parser.addOptions({themeOpt, selectOpt, detailsOpt, shotOpt, shotAfterOpt, sizeOpt, feedOpt, checkOpt, installOpt});
    parser.addPositionalArgument(QStringLiteral("folder"), QStringLiteral("The folder (or file) to open. Your home folder if you leave it out."), QStringLiteral("[folder]"));
    parser.process(app);

    rbfiles::Updater &updater = rbfiles::Updater::instance();
    if (parser.isSet(feedOpt)) updater.setFeed(parser.value(feedOpt));
    if (parser.isSet(checkOpt)) {
        // no window: check, download if this copy installs updates itself, and report (for scripts and tests)
        const bool installAfter = parser.isSet(installOpt);
        if (!installAfter) updater.holdInstall();
        QObject::connect(&updater, &rbfiles::Updater::changed, &app, [&updater, installAfter] {
            using S = rbfiles::Updater::State;
            const auto &r = updater.release();
            switch (updater.state()) {
            case S::UpToDate:
                std::printf("up to date: %s is the newest (%s)\n", qPrintable(QCoreApplication::applicationVersion()), qPrintable(r.version));
                QCoreApplication::exit(0);
                break;
            case S::Available:
                if (!updater.canInstall()) {
                    std::printf("available: %s at %s (%s)\n", qPrintable(r.version), qPrintable(r.url), qPrintable(updater.kindText()));
                    QCoreApplication::exit(10);
                }
                break;
            case S::Ready:
                std::printf("ready: %s, checked against SHA256SUMS: %s\n", qPrintable(r.version), qPrintable(updater.readyFile()));
                std::fflush(stdout);
                if (!(installAfter && updater.install(false))) QCoreApplication::exit(10);
                break;
            case S::Failed:
                std::printf("failed: %s\n", qPrintable(updater.error()));
                QCoreApplication::exit(1);
                break;
            default:
                break;
            }
            std::fflush(stdout);
        });
        updater.check(true);
        return app.exec();
    }

    rbfiles::MainWindow window(parser.value(themeOpt));
    if (parser.isSet(sizeOpt)) {
        const QStringList wh = parser.value(sizeOpt).split(QLatin1Char('x'));
        if (wh.size() == 2) window.resize(wh[0].toInt(), wh[1].toInt());
    }
    const QStringList rest = parser.positionalArguments();
    // with no folder given, the tabs from last time (or Home); every folder given opens a tab
    if (rest.isEmpty()) {
        if (!window.restoreTabs()) window.navigate(QDir::homePath());
    } else {
        for (int i = 0; i < rest.size(); ++i) {
            QString p = rest[i];
            if (p.startsWith(QLatin1String("file://"))) p = QUrl(p).toLocalFile();
            p = QDir::cleanPath(QFileInfo(p).absoluteFilePath());   // Explorer passes "C:\." for a drive
            if (i == 0) window.navigate(p);
            else window.newTab(p);
        }
    }
    if (parser.isSet(detailsOpt)) QMetaObject::invokeMethod(&window, [&window] {
        for (QAction *a : window.actions())
            if (a->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_2)) a->trigger();
    }, Qt::QueuedConnection);
    if (parser.isSet(selectOpt)) window.selectName(parser.value(selectOpt));
    window.show();

    // macOS: a folder dropped on RB-Files in the Dock (or opened with it from the Finder) opens in a new tab
    struct OpenFiles : QObject {
        rbfiles::MainWindow *window;
        explicit OpenFiles(rbfiles::MainWindow *w) : window(w) {}
        bool eventFilter(QObject *o, QEvent *e) override
        {
            if (e->type() != QEvent::FileOpen) return QObject::eventFilter(o, e);
            QString p = static_cast<QFileOpenEvent *>(e)->file();
            if (p.isEmpty()) p = static_cast<QFileOpenEvent *>(e)->url().toLocalFile();
            if (!p.isEmpty()) {
                const QFileInfo fi(p);
                window->newTab(fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath());
                window->raise();
                window->activateWindow();
            }
            return true;
        }
    } openFiles(&window);
    app.installEventFilter(&openFiles);

    if (!parser.isSet(shotOpt)) QTimer::singleShot(4000, &updater, [&updater] { updater.checkIfDue(); });   // not while starting up

    if (parser.isSet(shotOpt)) {
        const QString file = parser.value(shotOpt);
        QTimer::singleShot(parser.value(shotAfterOpt).toInt(), &window, [&window, file] {
            const bool ok = window.grab().save(file);
            std::printf("%s %s\n", ok ? "saved" : "could not save", qPrintable(file));
            // what the sidebar showed, so tests can check it without looking at the picture
            if (auto *side = window.findChild<QTreeWidget *>()) {
                for (int i = 0; i < side->topLevelItemCount(); ++i) {
                    const QTreeWidgetItem *section = side->topLevelItem(i);
                    std::printf("sidebar: [%s]\n", qPrintable(section->text(0)));
                    for (int j = 0; j < section->childCount(); ++j) {
                        const QTreeWidgetItem *it = section->child(j);
                        const qint64 total = it->data(0, Qt::UserRole + 2).toLongLong();
                        std::printf("sidebar:   %s%s\n", qPrintable(it->text(0)),
                                    total > 0 ? qPrintable(QStringLiteral(" (bar: %1 free of %2)").arg(it->data(0, Qt::UserRole + 3).toLongLong()).arg(total)) : "");
                    }
                }
            }
            std::fflush(stdout);
            QApplication::exit(ok ? 0 : 1);
        });
    }
    return app.exec();
}
