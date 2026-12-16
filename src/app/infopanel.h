// RB-Files: the panel on the right: what's selected, a preview, and for .rbicrate files a full
// check of the crate (every file's SHA-256, what's missing, what's been slipped in). (MIT)
#pragma once

#include "palette.h"

#include <QFileInfo>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QVBoxLayout;

namespace rbfiles {

class IconProvider;

class InfoPanel : public QWidget {
    Q_OBJECT
public:
    InfoPanel(IconProvider *icons, QWidget *parent = nullptr);
    void showFiles(const QList<QFileInfo> &files, const QString &folder);

signals:
    void runInTerminal(const QString &file);     // .rbis: rbis FILE in RB-Term
    void openWith(const QString &program, const QString &file);

private:
    void showOne(const QFileInfo &f);
    void showCrate(const QString &path);
    void previewText(const QString &path);
    void previewImage(const QString &path);
    void clearExtras();

    IconProvider *m_icons;
    QLabel *m_icon, *m_name, *m_kind, *m_facts, *m_crateStatus, *m_crateFacts, *m_image;
    QPlainTextEdit *m_text, *m_issues;
    QPushButton *m_action, *m_action2;
    QString m_actionFile;
    quint64 m_generation = 0;
};

} // namespace rbfiles
