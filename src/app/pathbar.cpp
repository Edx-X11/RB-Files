// RB-Files: path bar. (MIT)
#include "pathbar.h"

#include <QCompleter>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QStackedLayout>
#include <QStorageInfo>
#include <QToolButton>

namespace rbfiles {

PathBar::PathBar(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("pathBar"));
    setAttribute(Qt::WA_StyledBackground);
    setMinimumHeight(34);
    m_stack = new QStackedLayout(this);
    m_stack->setContentsMargins(0, 0, 0, 0);

    m_crumbs = new QWidget(this);
    m_crumbLayout = new QHBoxLayout(m_crumbs);
    m_crumbLayout->setContentsMargins(6, 2, 6, 2);
    m_crumbLayout->setSpacing(0);
    m_stack->addWidget(m_crumbs);

    m_edit = new QLineEdit(this);
    m_edit->setClearButtonEnabled(true);
    auto *dirs = new QFileSystemModel(m_edit);
    dirs->setFilter(QDir::AllDirs | QDir::NoDotAndDotDot | QDir::Drives);
    dirs->setRootPath(QString());
    auto *completer = new QCompleter(dirs, m_edit);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_edit->setCompleter(completer);
    m_stack->addWidget(m_edit);
    connect(m_edit, &QLineEdit::returnPressed, this, [this] {
        QString t = m_edit->text().trimmed();
        if (t.startsWith(QLatin1Char('~'))) t = QDir::homePath() + t.mid(1);
        m_stack->setCurrentWidget(m_crumbs);
        if (QFileInfo(t).isDir()) emit pathChosen(QDir::cleanPath(QDir::fromNativeSeparators(t)));
    });
    m_edit->installEventFilter(this);
    connect(m_edit, &QLineEdit::editingFinished, this, [this] {
        if (!m_edit->hasFocus()) m_stack->setCurrentWidget(m_crumbs);
    });
}

void PathBar::setPath(const QString &path)
{
    m_path = QDir::cleanPath(path);
    rebuild();
}

void PathBar::edit()
{
    m_edit->setText(QDir::toNativeSeparators(m_path));
    m_stack->setCurrentWidget(m_edit);
    m_edit->setFocus();
    m_edit->selectAll();
}

void PathBar::mousePressEvent(QMouseEvent *)
{
    edit();
}

bool PathBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_edit && event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
        m_stack->setCurrentWidget(m_crumbs);
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void PathBar::rebuild()
{
    while (QLayoutItem *item = m_crumbLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    // Home and what's under it are shown from Home; anything else from the drive.
    const QString home = QDir::cleanPath(QDir::homePath());
    QStringList parts;
    QString base;
    if (m_path == home || m_path.startsWith(home + QLatin1Char('/'))) {
        base = home;
        parts = m_path.mid(home.size()).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    } else {
        base = QDir::cleanPath(QStorageInfo(m_path).rootPath());   // "/", a mounted drive, or D:/
        if (base.isEmpty() || !m_path.startsWith(base)) base = QStringLiteral("/");
        parts = m_path.mid(base.size()).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    }
    auto addCrumb = [this](const QString &label, const QString &target, bool last) {
        auto *b = new QToolButton(m_crumbs);
        b->setText(label);
        b->setAutoRaise(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(QDir::toNativeSeparators(target));
        if (last) b->setObjectName(QStringLiteral("crumbLast"));
        connect(b, &QToolButton::clicked, this, [this, target] { emit pathChosen(target); });
        m_crumbLayout->addWidget(b);
    };
    const bool atBase = parts.isEmpty();
    addCrumb(base == home ? tr("Home") : QDir::toNativeSeparators(base), base, atBase);
    QString walk = base;
    for (int i = 0; i < parts.size(); ++i) {
        auto *sep = new QLabel(QStringLiteral("›"), m_crumbs);
        sep->setContentsMargins(2, 0, 2, 0);
        m_crumbLayout->addWidget(sep);
        walk = QDir::cleanPath(walk + QLatin1Char('/') + parts[i]);
        addCrumb(parts[i], walk, i == parts.size() - 1);
    }
    m_crumbLayout->addStretch(1);
    m_stack->setCurrentWidget(m_crumbs);
}

} // namespace rbfiles
