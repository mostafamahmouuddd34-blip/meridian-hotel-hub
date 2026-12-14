#pragma once
// Small reusable building blocks that match the approved design.
#include "application/Services.h"
#include <QFrame>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <functional>

class QTableView;
class QAbstractItemModel;

namespace Ui {
QLabel *label(const QString &text, const QString &objectName = {}, QWidget *parent = nullptr);
QLabel *fieldLabel(const QString &text);
QLabel *chip(const QString &text, const QString &tone);   // draft / ok / urgent / info
QPushButton *button(const QString &text, const QString &kind = {});   // primary / urgent / link
QFrame *card(const QString &objectName = QStringLiteral("card"));
QWidget *field(const QString &caption, QWidget *input);   // caption above input
QFrame *statTile(const QString &caption, const QString &value, const QColor &valueColor = QColor());
void showError(QWidget *parent, const QString &message);
// Tests install a sink so errors are recorded instead of opening a modal box.
void setErrorSink(std::function<void(const QString &)> sink);
void showInfo(QWidget *parent, const QString &title, const QString &message);
void setMessage(QLabel *label, const QString &text, bool ok);   // green success / red error line
bool confirm(QWidget *parent, const QString &title, const QString &question, const QString &yesText);
// Runs fn; shows a DomainError as a message box. Returns false if it failed.
bool guarded(QWidget *parent, const std::function<void()> &fn);
void clearLayout(QLayout *layout);
// A styled, row-selecting table. fitRows: grow to show every row instead of scrolling.
QTableView *table(QAbstractItemModel *model, bool fitRows = false);
void fitTableHeight(QTableView *view, int minRows = 1);
}

// Scrollable page with a big title and subtitle; content goes into body().
class PageView : public QScrollArea {
    Q_OBJECT
public:
    PageView(const QString &title, const QString &subtitle, QWidget *parent = nullptr);
    QVBoxLayout *body() const { return m_body; }
    void setSubtitle(const QString &text);
    virtual void refresh() {}
    virtual void focusEvent(int /*eventId*/) {}   // open a specific event when navigated from a to-do
signals:
    void navigate(Page page, int eventId);
    void dataChanged();
private:
    QVBoxLayout *m_body;
    QLabel *m_subtitle;
};

// The to-do list used by the Operations and Sales dashboards.
class TodoList : public QFrame {
    Q_OBJECT
public:
    explicit TodoList(QWidget *parent = nullptr);
    void setItems(const QVector<TodoItem> &items, const QString &emptyText);
signals:
    void activated(const TodoItem &item);
private:
    QVBoxLayout *m_rows;
};

// Activity timeline ("Latest activity").
class Timeline : public QWidget {
    Q_OBJECT
public:
    explicit Timeline(QWidget *parent = nullptr);
    void setActivities(const QVector<Activity> &items, bool showWho, int max = 8);
private:
    QVBoxLayout *m_layout;
};

// Seven-day bar chart for team performance (QPainter, no extra Qt modules).
class BarChart : public QWidget {
    Q_OBJECT
public:
    explicit BarChart(QWidget *parent = nullptr);
    void setValues(const QVector<int> &values, const QStringList &labels);
    QSize sizeHint() const override { return {280, 120}; }
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QVector<int> m_values;
    QStringList m_labels;
};
