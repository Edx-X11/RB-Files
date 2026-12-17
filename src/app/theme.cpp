// RB-Files: theme. (MIT)
#include "theme.h"

#include <QApplication>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QStyleHints>

namespace rbfiles {

bool systemIsDark()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const auto scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme == Qt::ColorScheme::Light) return false;
    if (scheme == Qt::ColorScheme::Dark) return true;
#endif
    return QGuiApplication::palette().window().color().lightness() < 128;
}

const Palette &themePalette(const QString &setting)
{
    return paletteByName(setting.toStdString(), systemIsDark());
}

QColor qcolor(Rgb c, int alpha) { return QColor(c.r, c.g, c.b, alpha); }

static QString css(Rgb c, double a = 1.0)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.r).arg(c.g).arg(c.b).arg(a);
}

QString styleSheetFor(const Palette &p)
{
    // %1 frame  %2 surface  %3 raised  %4 text  %5 muted  %6 accent  %7 border  %8 background  %9 selection  %10 bright  %11 accentStrong
    return QStringLiteral(
               "QMainWindow, QDialog { background: %1; }"
               "QWidget { color: %4; }"
               "QToolBar { background: %1; border: 0; padding: 6px 8px; spacing: 4px; }"
               "QToolButton { background: transparent; border: 0; border-radius: 8px; padding: 5px; }"
               "QToolButton:hover { background: %3; }"
               "QToolButton:checked { background: %3; }"
               "QToolButton:pressed { background: %9; }"
               "#pathBar { background: %2; border: 1px solid %7; border-radius: 9px; }"
               "#pathBar QToolButton { padding: 3px 7px; border-radius: 6px; font-size: 10pt; }"
               "#pathBar QToolButton#crumbLast { color: %10; font-weight: bold; }"
               "#pathBar QLabel { color: %5; }"
               "QLineEdit { background: %2; border: 1px solid %7; border-radius: 9px; padding: 5px 9px; selection-background-color: %9; }"
               "QLineEdit:focus { border-color: %6; }"
               "#sidebar { background: %1; border: 0; padding: 4px; outline: 0; }"
               "#sidebar::item { padding: 5px 6px; border-radius: 8px; }"
               "#sidebar::item:hover { background: %3; }"
               "#sidebar::item:selected { background: %9; color: %10; }"
               "QAbstractItemView#files { background: %8; border: 1px solid %7; border-radius: 12px; padding: 6px; outline: 0;"
               "  selection-background-color: %9; selection-color: %10; }"
               "QAbstractItemView#files::item { border-radius: 8px; padding: 2px; }"
               "QAbstractItemView#files::item:hover { background: %3; }"
               "QAbstractItemView#files::item:selected { background: %9; color: %10; }"
               "QHeaderView { background: transparent; }"
               "QHeaderView::section { background: transparent; color: %5; border: 0; border-bottom: 1px solid %7; padding: 4px 8px; }"
               "#infoPanel { background: %2; border: 1px solid %7; border-radius: 12px; }"
               "#infoPanel QLabel#infoName { color: %10; font-size: 13pt; font-weight: bold; }"
               "#infoPanel QLabel#infoKind, #infoPanel QLabel[muted=\"true\"] { color: %5; }"
               "#infoPanel QLabel#crateOk { color: %6; font-weight: bold; }"
               "#infoPanel QLabel#crateBad { color: %11; font-weight: bold; }"
               "#infoPanel QPlainTextEdit { background: %8; border: 1px solid %7; border-radius: 8px; color: %4; }"
               "#infoPanel QPushButton { background: %3; border: 1px solid %7; border-radius: 8px; padding: 6px 10px; }"
               "#infoPanel QPushButton:hover { border-color: %6; }"
               "QTabBar#tabs::tab { background: transparent; color: %5; padding: 5px 12px; border: 0; border-radius: 8px; margin-right: 3px; }"
               "QTabBar#tabs::tab:selected { background: %3; color: %10; }"
               "QTabBar#tabs::tab:hover:!selected { background: %2; }"
               "#updateBanner { background: %2; border: 1px solid %6; border-radius: 10px; }"
               "#updateBanner QLabel { color: %4; }"
               "#updateBanner QPushButton { background: %3; border: 1px solid %7; border-radius: 8px; padding: 4px 10px; }"
               "#updateBanner QPushButton:hover { border-color: %6; }"
               "#updateBanner QPushButton#updatePrimary { background: %9; color: %10; font-weight: bold; }"
               "QStatusBar { background: %1; color: %5; }"
               "QStatusBar::item { border: 0; }"
               "QMenu { background: %2; color: %4; border: 1px solid %7; padding: 4px; }"
               "QMenu::item { padding: 6px 22px 6px 10px; border-radius: 6px; }"
               "QMenu::item:selected { background: %3; }"
               "QMenu::item:disabled { color: %5; }"
               "QMenu::separator { height: 1px; background: %7; margin: 4px 8px; }"
               "QSplitter::handle { background: transparent; }"
               "QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }"
               "QScrollBar::handle:vertical { background: %7; border-radius: 4px; min-height: 30px; }"
               "QScrollBar::handle:vertical:hover { background: %6; }"
               "QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }"
               "QScrollBar::handle:horizontal { background: %7; border-radius: 4px; min-width: 30px; }"
               "QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }"
               "QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }"
               "QPushButton { background: %3; border: 1px solid %7; border-radius: 8px; padding: 6px 14px; }"
               "QPushButton:hover { border-color: %6; }"
               "QPushButton:default { background: %6; color: %8; border-color: %6; }"
               "QProgressBar { background: %2; border: 1px solid %7; border-radius: 6px; text-align: center; }"
               "QProgressBar::chunk { background: %6; border-radius: 5px; }")
        .arg(css(p.frame), css(p.surface), css(p.raised), css(p.foreground), css(p.textMuted), css(p.accent), css(p.border),
             css(p.background), css(p.selection))
        .arg(css(p.textBright), css(p.accentStrong));
}

void applyQtPalette(const Palette &p)
{
    QPalette q;
    q.setColor(QPalette::Window, qcolor(p.frame));
    q.setColor(QPalette::WindowText, qcolor(p.foreground));
    q.setColor(QPalette::Base, qcolor(p.background));
    q.setColor(QPalette::AlternateBase, qcolor(p.surface));
    q.setColor(QPalette::Text, qcolor(p.foreground));
    q.setColor(QPalette::Button, qcolor(p.raised));
    q.setColor(QPalette::ButtonText, qcolor(p.foreground));
    q.setColor(QPalette::Highlight, qcolor(p.selection));
    q.setColor(QPalette::HighlightedText, qcolor(p.textBright));
    q.setColor(QPalette::ToolTipBase, qcolor(p.surface));
    q.setColor(QPalette::ToolTipText, qcolor(p.foreground));
    q.setColor(QPalette::PlaceholderText, qcolor(p.textMuted));
    q.setColor(QPalette::Link, qcolor(p.accent));
    q.setColor(QPalette::Disabled, QPalette::Text, qcolor(p.textMuted));
    q.setColor(QPalette::Disabled, QPalette::WindowText, qcolor(p.textMuted));
    q.setColor(QPalette::Disabled, QPalette::ButtonText, qcolor(p.textMuted));
    QApplication::setPalette(q);
}

// Each glyph is drawn on a 24x24 grid with 1.8-wide round strokes, like RBiPlane's line glyphs.
static void drawGlyph(QPainter &g, const QString &name)
{
    QPainterPath path;
    auto line = [&](double x1, double y1, double x2, double y2) { path.moveTo(x1, y1); path.lineTo(x2, y2); };
    if (name == "back") { line(14.5, 6, 8.5, 12); line(8.5, 12, 14.5, 18); }
    else if (name == "forward") { line(9.5, 6, 15.5, 12); line(15.5, 12, 9.5, 18); }
    else if (name == "up") { line(6, 14.5, 12, 8.5); line(12, 8.5, 18, 14.5); }
    else if (name == "refresh") {
        path.arcMoveTo(5.5, 5.5, 13, 13, 30);
        path.arcTo(5.5, 5.5, 13, 13, 30, 280);
        line(17.6, 5.2, 17.6, 9.3); line(17.6, 9.3, 13.5, 9.3);
    } else if (name == "grid") {
        for (double x : {5.0, 13.5})
            for (double y : {5.0, 13.5}) path.addRoundedRect(x, y, 5.5, 5.5, 1.4, 1.4);
    } else if (name == "list") {
        for (double y : {7.0, 12.0, 17.0}) { line(9, y, 19, y); path.addEllipse(QPointF(5.5, y), 0.7, 0.7); }
    } else if (name == "search") {
        path.addEllipse(QPointF(10.5, 10.5), 5, 5);
        line(14.2, 14.2, 19, 19);
    } else if (name == "terminal") {
        path.addRoundedRect(3.5, 5, 17, 14, 2.5, 2.5);
        line(7.5, 9.5, 10.5, 12); line(10.5, 12, 7.5, 14.5); line(12.5, 15, 16.5, 15);
    } else if (name == "new-folder") {
        path.moveTo(3.5, 7.5); path.lineTo(3.5, 18); path.lineTo(20.5, 18); path.lineTo(20.5, 9); path.lineTo(11.5, 9);
        path.lineTo(9.5, 6.5); path.lineTo(4.5, 6.5); path.closeSubpath();
        line(12, 11, 12, 16); line(9.5, 13.5, 14.5, 13.5);
    } else if (name == "info") {
        path.addEllipse(QPointF(12, 12), 8, 8);
        line(12, 11, 12, 16);
        path.addEllipse(QPointF(12, 8), 0.6, 0.6);
    } else if (name == "hidden") {
        path.moveTo(3.5, 12); path.quadTo(12, 3.5, 20.5, 12); path.quadTo(12, 20.5, 3.5, 12);
        path.addEllipse(QPointF(12, 12), 2.6, 2.6);
    } else if (name == "trash") {
        line(4.5, 7, 19.5, 7); line(9.5, 7, 10, 4.5); line(10, 4.5, 14, 4.5); line(14, 4.5, 14.5, 7);
        path.moveTo(6.5, 7); path.lineTo(7.5, 19.5); path.lineTo(16.5, 19.5); path.lineTo(17.5, 7);
        line(10.5, 10, 10.5, 16.5); line(13.5, 10, 13.5, 16.5);
    } else if (name == "menu") {
        for (double y : {7.0, 12.0, 17.0}) line(5, y, 19, y);
    }
    g.drawPath(path);
}

QIcon glyphIcon(const QString &name, const Palette &p)
{
    QIcon icon;
    for (int size : {16, 22, 24, 32, 48}) {
        for (int dpr : {1, 2}) {
            QPixmap pm(size * dpr, size * dpr);
            pm.fill(Qt::transparent);
            QPainter g(&pm);
            g.setRenderHint(QPainter::Antialiasing);
            g.scale(size * dpr / 24.0, size * dpr / 24.0);
            g.setPen(QPen(qcolor(p.foreground), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.setBrush(Qt::NoBrush);
            drawGlyph(g, name);
            g.end();
            pm.setDevicePixelRatio(dpr);
            icon.addPixmap(pm, QIcon::Normal);
        }
    }
    return icon;
}

void useIconTheme(const Palette &p)
{
    QStringList paths = QIcon::themeSearchPaths();
    if (!paths.contains(QStringLiteral(":/icons"))) {
        paths.prepend(QStringLiteral(":/icons"));
        QIcon::setThemeSearchPaths(paths);
    }
    static const QString systemTheme = QIcon::themeName();
    if (!systemTheme.isEmpty() && systemTheme != QLatin1String("hicolor") && QIcon::fallbackThemeName().isEmpty())
        QIcon::setFallbackThemeName(systemTheme);
    QIcon::setThemeName(p.dark ? QStringLiteral("RBiPlane") : QStringLiteral("RBiPlane-Dawn"));
}

} // namespace rbfiles
