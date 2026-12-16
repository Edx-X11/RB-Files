// RB-Files: info panel. (MIT)
#include "infopanel.h"
#include "crate.h"
#include "files.h"
#include "iconprovider.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QLabel>
#include <QLocale>
#include <QMimeDatabase>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QStandardPaths>
#include <QStyle>
#include <QVBoxLayout>

#include <thread>

namespace rbfiles {

static QLabel *label(QWidget *parent, const QString &object = {}, bool muted = false)
{
    auto *l = new QLabel(parent);
    l->setWordWrap(true);
    l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    if (!object.isEmpty()) l->setObjectName(object);
    if (muted) l->setProperty("muted", true);
    return l;
}

InfoPanel::InfoPanel(IconProvider *icons, QWidget *parent) : QWidget(parent), m_icons(icons)
{
    setObjectName(QStringLiteral("infoPanel"));
    setAttribute(Qt::WA_StyledBackground);
    setMinimumWidth(240);
    setMaximumWidth(380);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(16, 16, 16, 16);
    v->setSpacing(8);
    m_icon = new QLabel(this);
    m_icon->setAlignment(Qt::AlignCenter);
    m_icon->setMinimumHeight(84);
    m_image = new QLabel(this);
    m_image->setAlignment(Qt::AlignCenter);
    m_name = label(this, QStringLiteral("infoName"));
    m_name->setAlignment(Qt::AlignHCenter);
    m_kind = label(this, QStringLiteral("infoKind"));
    m_kind->setAlignment(Qt::AlignHCenter);
    m_facts = label(this);
    m_facts->setTextFormat(Qt::RichText);
    m_crateStatus = label(this, QStringLiteral("crateOk"));
    m_crateFacts = label(this);
    m_crateFacts->setTextFormat(Qt::RichText);
    m_issues = new QPlainTextEdit(this);
    m_issues->setReadOnly(true);
    m_issues->setMaximumHeight(140);
    m_text = new QPlainTextEdit(this);
    m_text->setReadOnly(true);
    m_text->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont mono(QStringLiteral("monospace"));
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSizeF(font().pointSizeF() * 0.9);
    m_text->setFont(mono);
    m_issues->setFont(mono);
    m_action = new QPushButton(this);
    m_action2 = new QPushButton(this);
    for (QWidget *w : std::initializer_list<QWidget *>{m_icon, m_image, m_name, m_kind, m_facts, m_crateStatus, m_crateFacts, m_issues,
                                                       m_text, m_action, m_action2})
        v->addWidget(w);
    v->addStretch(1);
    connect(m_action, &QPushButton::clicked, this, [this] {
        const QString act = m_action->property("act").toString();
        if (act == QLatin1String("run")) emit runInTerminal(m_actionFile);
        else emit openWith(act, m_actionFile);
    });
    connect(m_action2, &QPushButton::clicked, this, [this] { emit openWith(m_action2->property("act").toString(), m_actionFile); });
    clearExtras();
}

void InfoPanel::clearExtras()
{
    ++m_generation;   // any crate check still running is now out of date
    for (QWidget *w : std::initializer_list<QWidget *>{m_image, m_crateStatus, m_crateFacts, m_issues, m_text, m_action, m_action2})
        w->hide();
}

void InfoPanel::showFiles(const QList<QFileInfo> &files, const QString &folder)
{
    clearExtras();
    if (files.size() == 1) {
        showOne(files.first());
        return;
    }
    if (files.isEmpty()) {
        showOne(QFileInfo(folder));
        return;
    }
    qint64 bytes = 0;
    int dirs = 0;
    for (const QFileInfo &f : files) {
        if (f.isDir()) ++dirs;
        else bytes += f.size();
    }
    m_icon->setPixmap(QIcon::fromTheme(QStringLiteral("folder-open")).pixmap(64, 64));
    m_name->setText(tr("%n items selected", nullptr, int(files.size())));
    m_kind->setText(dirs ? tr("%n folders and %1", nullptr, dirs).arg(tr("%n files", nullptr, int(files.size()) - dirs))
                         : tr("%n files", nullptr, int(files.size())));
    m_facts->setText(dirs ? tr("Files: %1, not counting what's in the folders").arg(QString::fromStdString(humanSize(quint64(bytes))))
                          : tr("Together: %1").arg(QString::fromStdString(humanSize(quint64(bytes)))));
}

void InfoPanel::showOne(const QFileInfo &f)
{
    const QLocale loc;
    m_icon->setPixmap(m_icons->icon(f).pixmap(72, 72));
    m_name->setText(f.isRoot() ? QDir::toNativeSeparators(f.absoluteFilePath()) : f.fileName());
    m_kind->setText(m_icons->type(f));
    QStringList facts;
    auto row = [&](const QString &k, const QString &v) {
        facts << QStringLiteral("<tr><td style='padding-right:10px; opacity:.7'>%1</td><td>%2</td></tr>").arg(k.toHtmlEscaped(), v.toHtmlEscaped());
    };
    if (f.isDir()) {
        const QDir d(f.absoluteFilePath());
        const int n = int(d.entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size());
        row(tr("Holds"), tr("%n items", nullptr, n));
    } else {
        row(tr("Size"), QString::fromStdString(humanSize(quint64(f.size()))) +
                            (f.size() >= 1000 ? QStringLiteral(" (%1 bytes)").arg(loc.toString(f.size())) : QString()));
    }
    row(tr("Modified"), loc.toString(f.lastModified(), QLocale::ShortFormat));
    if (f.birthTime().isValid()) row(tr("Created"), loc.toString(f.birthTime(), QLocale::ShortFormat));
    row(tr("Where"), QDir::toNativeSeparators(f.absolutePath()));
    if (f.isSymLink()) row(tr("Points to"), QDir::toNativeSeparators(f.symLinkTarget()));
    m_facts->setText(QStringLiteral("<table>") + facts.join(QString()) + QStringLiteral("</table>"));
    if (f.isDir()) return;

    const QString path = f.absoluteFilePath();
    const QString lower = f.fileName().toLower();
    if (lower.endsWith(QLatin1String(".rbicrate"))) {
        showCrate(path);
        return;
    }
    const QMimeType mt = QMimeDatabase().mimeTypeForFile(f);
    if (mt.name().startsWith(QLatin1String("image/")) && QImageReader(path).canRead()) {
        previewImage(path);
    } else if (lower.endsWith(QLatin1String(".rbis")) || mt.inherits(QStringLiteral("text/plain")) ||
               mt.inherits(QStringLiteral("application/json"))) {
        previewText(path);
    }
    if (lower.endsWith(QLatin1String(".rbis"))) {
        m_action->setText(tr("Run in RB-Term"));
        m_action->setProperty("act", QStringLiteral("run"));
        m_actionFile = path;
        m_action->show();
    } else if (lower.endsWith(QLatin1String(".quill.json")) || lower.endsWith(QLatin1String(".docx"))) {
        if (!QStandardPaths::findExecutable(QStringLiteral("edx-quill")).isEmpty()) {
            m_action->setText(tr("Open in EDX Quill"));
            m_action->setProperty("act", QStringLiteral("edx-quill"));
            m_actionFile = path;
            m_action->show();
        }
    }
}

void InfoPanel::previewImage(const QString &path)
{
    QImageReader r(path);
    r.setAutoTransform(true);
    const QSize s = r.size();
    if (s.isValid()) r.setScaledSize(s.scaled(QSize(320, 240), Qt::KeepAspectRatio));
    const QImage img = r.read();
    if (img.isNull()) return;
    m_image->setPixmap(QPixmap::fromImage(img));
    m_image->show();
    if (s.isValid()) m_kind->setText(m_kind->text() + QStringLiteral(" · %1 × %2").arg(s.width()).arg(s.height()));
}

void InfoPanel::previewText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return;
    const QByteArray head = file.read(8192);
    if (head.contains('\0')) return;   // not text after all
    QString text = QString::fromUtf8(head);
    const QStringList lines = text.split(QLatin1Char('\n'));
    text = lines.mid(0, 60).join(QLatin1Char('\n'));
    m_text->setPlainText(text);
    m_text->show();
}

void InfoPanel::showCrate(const QString &path)
{
    m_crateStatus->setObjectName(QStringLiteral("crateOk"));
    m_crateStatus->setText(tr("Checking the crate…"));
    m_crateStatus->show();
    if (!QStandardPaths::findExecutable(QStringLiteral("rbicrate")).isEmpty()) {
        m_action2->setText(tr("Open in RBI Crate"));
        m_action2->setProperty("act", QStringLiteral("rbicrate"));
        m_actionFile = path;
        m_action2->show();
    }
    const quint64 gen = m_generation;
    QPointer<InfoPanel> self(this);
    std::thread([self, gen, path] {
        CrateReport r = verifyCrate(QFile::encodeName(path).toStdString());
        QMetaObject::invokeMethod(qApp, [self, gen, r = std::move(r)] {
            if (!self || self->m_generation != gen) return;
            auto q = [](const std::string &s) { return QString::fromStdString(s).toHtmlEscaped(); };
            if (!r.isCrate) {
                self->m_crateStatus->setObjectName(QStringLiteral("crateBad"));
                self->m_crateStatus->setText(tr("This isn't a crate RB-Files can read: %1").arg(QString::fromStdString(r.error)));
            } else {
                self->m_crateStatus->setObjectName(r.verified ? QStringLiteral("crateOk") : QStringLiteral("crateBad"));
                int ok = 0;
                for (const auto &f : r.files) ok += f.ok ? 1 : 0;
                self->m_crateStatus->setText(r.verified ? tr("✓ Verified: all %n files match their SHA-256", nullptr, int(r.files.size()))
                                                        : tr("✗ Changed since it was sealed: %n problems", nullptr, int(r.issues.size())));
                QStringList rows;
                auto row = [&](const QString &k, const QString &v) {
                    if (!v.isEmpty()) rows << QStringLiteral("<tr><td style='padding-right:10px; opacity:.7'>%1</td><td>%2</td></tr>").arg(k, v);
                };
                row(tr("Crate"), q(r.name));
                row(tr("Kind"), q(r.kind));
                row(tr("Files"), tr("%1 of %2 intact").arg(ok).arg(r.files.size()) + QStringLiteral(", ") +
                                     QString::fromStdString(humanSize(r.totalSize)));
                row(tr("By"), q(r.author));
                row(tr("Sealed"), q(r.created));
                if (!r.tags.empty()) {
                    QStringList tags;
                    for (const auto &t : r.tags) tags << q(t);
                    row(tr("Tags"), tags.join(QStringLiteral(", ")));
                }
                row(tr("Format"), r.legacy ? tr("an earlier rbi crate") : QStringLiteral(".rbicrate ") + q(r.specVersion));
                self->m_crateFacts->setText(QStringLiteral("<table>") + rows.join(QString()) + QStringLiteral("</table>"));
                self->m_crateFacts->show();
                if (!r.issues.empty()) {
                    QStringList lines;
                    for (const auto &i : r.issues)
                        lines << QStringLiteral("%1  %2\n    %3").arg(QString::fromLatin1(CrateIssue::code(i.kind)), QString::fromStdString(i.path),
                                                                   QString::fromStdString(i.detail));
                    self->m_issues->setPlainText(lines.join(QLatin1Char('\n')));
                    self->m_issues->show();
                }
            }
            self->m_crateStatus->style()->unpolish(self->m_crateStatus);
            self->m_crateStatus->style()->polish(self->m_crateStatus);
        }, Qt::QueuedConnection);
    }).detach();
}

} // namespace rbfiles
