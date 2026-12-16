// RB-Files: a file manager for Linux, Windows and RBI OS, in E_DX Rose. (MIT)
#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QStyleFactory>
#include <QSvgRenderer>
#include <QTimer>
#include <QUrl>
#include <QAction>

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

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("RB-Files: a file manager for Linux, Windows and RBI OS, in E_DX Rose."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption themeOpt(QStringLiteral("theme"), QStringLiteral("rose, dawn or auto."), QStringLiteral("theme"));
    QCommandLineOption selectOpt(QStringLiteral("select"), QStringLiteral("Select this file in the folder."), QStringLiteral("name"));
    QCommandLineOption detailsOpt(QStringLiteral("details"), QStringLiteral("Start in the details view."));
    QCommandLineOption shotOpt(QStringLiteral("screenshot"), QStringLiteral("Save a picture of the window and exit (for tests)."), QStringLiteral("file"));
    QCommandLineOption shotAfterOpt(QStringLiteral("screenshot-after"), QStringLiteral("Milliseconds to wait before --screenshot."), QStringLiteral("ms"), QStringLiteral("2000"));
    QCommandLineOption sizeOpt(QStringLiteral("size"), QStringLiteral("Window size, such as 1100x680."), QStringLiteral("WxH"));
    parser.addOptions({themeOpt, selectOpt, detailsOpt, shotOpt, shotAfterOpt, sizeOpt});
    parser.addPositionalArgument(QStringLiteral("folder"), QStringLiteral("The folder (or file) to open. Your home folder if you leave it out."), QStringLiteral("[folder]"));
    parser.process(app);

    rbfiles::MainWindow window(parser.value(themeOpt));
    if (parser.isSet(sizeOpt)) {
        const QStringList wh = parser.value(sizeOpt).split(QLatin1Char('x'));
        if (wh.size() == 2) window.resize(wh[0].toInt(), wh[1].toInt());
    }
    const QStringList rest = parser.positionalArguments();
    // with no folder given, the tabs from last time (or Home); every folder given opens a tab
    if (rest.isEmpty() || parser.isSet(shotOpt)) {
        if (!rest.isEmpty() || !window.restoreTabs()) {
            QString start = rest.isEmpty() ? QDir::homePath() : rest.first();
            if (start.startsWith(QLatin1String("file://"))) start = QUrl(start).toLocalFile();
            window.navigate(QFileInfo(start).absoluteFilePath());
        }
    } else {
        for (int i = 0; i < rest.size(); ++i) {
            QString p = rest[i];
            if (p.startsWith(QLatin1String("file://"))) p = QUrl(p).toLocalFile();
            p = QFileInfo(p).absoluteFilePath();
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

    if (parser.isSet(shotOpt)) {
        const QString file = parser.value(shotOpt);
        QTimer::singleShot(parser.value(shotAfterOpt).toInt(), &window, [&window, file] {
            const bool ok = window.grab().save(file);
            std::printf("%s %s\n", ok ? "saved" : "could not save", qPrintable(file));
            QApplication::exit(ok ? 0 : 1);
        });
    }
    return app.exec();
}
