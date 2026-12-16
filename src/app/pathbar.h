// RB-Files: where you are, as buttons you can click (Home › Projects › rb-files); click the
// empty end or press Ctrl+L to type a path instead. (MIT)
#pragma once

#include <QWidget>

class QHBoxLayout;
class QLineEdit;
class QStackedLayout;

namespace rbfiles {

class PathBar : public QWidget {
    Q_OBJECT
public:
    explicit PathBar(QWidget *parent = nullptr);
    void setPath(const QString &path);
    void edit();   // Ctrl+L

signals:
    void pathChosen(const QString &path);

protected:
    void mousePressEvent(QMouseEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void rebuild();
    QString m_path;
    QStackedLayout *m_stack;
    QWidget *m_crumbs;
    QHBoxLayout *m_crumbLayout;
    QLineEdit *m_edit;
};

} // namespace rbfiles
