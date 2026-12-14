#include "ui/Widgets.h"
#include "ui/Theme.h"
#include <QHBoxLayout>
#include <QHeaderView>
#include <QScrollBar>
#include <QTableView>
#include <QMessageBox>
#include <QPainter>
#include <QStyle>

QLabel *Ui::label(const QString &text, const QString &objectName, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    if (!objectName.isEmpty())
        l->setObjectName(objectName);
    l->setWordWrap(true);
    l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return l;
}

QLabel *Ui::fieldLabel(const QString &text)
{
    auto *l = new QLabel(text);
    l->setProperty("field", true);
    return l;
}

QLabel *Ui::chip(const QString &text, const QString &tone)
{
    auto *l = new QLabel(text);
    l->setObjectName(QStringLiteral("chip"));
    l->setProperty("tone", tone);
    l->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    return l;
}

QPushButton *Ui::button(const QString &text, const QString &kind)
{
    auto *b = new QPushButton(text);
    if (!kind.isEmpty())
        b->setProperty("kind", kind);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QFrame *Ui::card(const QString &objectName)
{
    auto *f = new QFrame;
    f->setObjectName(objectName);
    f->setAttribute(Qt::WA_StyledBackground, true);
    return f;
}

QWidget *Ui::field(const QString &caption, QWidget *input)
{
    auto *w = new QWidget;
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(5);
    auto *cap = fieldLabel(caption);
    cap->setBuddy(input);
    l->addWidget(cap);
    l->addWidget(input);
    return w;
}

QFrame *Ui::statTile(const QString &caption, const QString &value, const QColor &valueColor)
{
    auto *f = card();
    auto *l = new QVBoxLayout(f);
    l->setContentsMargins(18, 14, 18, 14);
    auto *v = label(value, QStringLiteral("bigNumber"));
    if (valueColor.isValid())
        v->setStyleSheet(QStringLiteral("color: %1;").arg(valueColor.name()));
    l->addWidget(label(caption, QStringLiteral("bigNumberLabel")));
    l->addWidget(v);
    return f;
}

namespace {
std::function<void(const QString &)> &errorSink()
{
    static std::function<void(const QString &)> sink;
    return sink;
}
}

void Ui::setErrorSink(std::function<void(const QString &)> sink) { errorSink() = std::move(sink); }

void Ui::showError(QWidget *parent, const QString &message)
{
    if (errorSink()) {
        errorSink()(message);
        return;
    }
    QMessageBox box(QMessageBox::Warning, QStringLiteral("Could not complete"), message, QMessageBox::Ok, parent);
    box.exec();
}

void Ui::showInfo(QWidget *parent, const QString &title, const QString &message)
{
    if (errorSink())   // under test: no modal boxes
        return;
    QMessageBox box(QMessageBox::Information, title, message, QMessageBox::Ok, parent);
    box.exec();
}

void Ui::setMessage(QLabel *label, const QString &text, bool ok)
{
    label->setObjectName(ok ? QStringLiteral("successText") : QStringLiteral("errorText"));
    label->setText(text);
    label->style()->unpolish(label);
    label->style()->polish(label);
    label->setVisible(!text.isEmpty());
}

bool Ui::confirm(QWidget *parent, const QString &title, const QString &question, const QString &yesText)
{
    QMessageBox box(QMessageBox::Question, title, question, QMessageBox::NoButton, parent);
    auto *yes = box.addButton(yesText, QMessageBox::AcceptRole);
    box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
    yes->setProperty("kind", "primary");
    box.exec();
    return box.clickedButton() == yes;
}

bool Ui::guarded(QWidget *parent, const std::function<void()> &fn)
{
    try {
        fn();
        return true;
    } catch (const DomainError &e) {
        showError(parent, e.message());
    } catch (const std::exception &e) {
        showError(parent, QString::fromLocal8Bit(e.what()));
    }
    return false;
}

void Ui::clearLayout(QLayout *layout)
{
    if (!layout)
        return;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        else if (QLayout *child = item->layout())
            clearLayout(child);
        delete item;
    }
}

QTableView *Ui::table(QAbstractItemModel *model, bool fitRows)
{
    auto *t = new QTableView;
    t->setModel(model);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->verticalHeader()->hide();
    t->horizontalHeader()->setStretchLastSection(true);
    t->horizontalHeader()->setHighlightSections(false);
    t->setShowGrid(false);
    t->setWordWrap(false);
    t->verticalHeader()->setDefaultSectionSize(40);
    if (fitRows) {
        t->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        QObject::connect(model, &QAbstractItemModel::modelReset, t, [t] { fitTableHeight(t); });
        QObject::connect(model, &QAbstractItemModel::rowsInserted, t, [t] { fitTableHeight(t); });
        QObject::connect(model, &QAbstractItemModel::rowsRemoved, t, [t] { fitTableHeight(t); });
        fitTableHeight(t);
    } else {
        t->setMinimumHeight(220);
        // size columns to their text so event and client names are not cut off
        QObject::connect(model, &QAbstractItemModel::modelReset, t, [t] {
            t->resizeColumnsToContents();
            t->horizontalHeader()->setStretchLastSection(true);
        });
        t->resizeColumnsToContents();
    }
    t->horizontalHeader()->setMaximumSectionSize(380);
    return t;
}

void Ui::fitTableHeight(QTableView *view, int minRows)
{
    view->resizeColumnsToContents();
    view->horizontalHeader()->setStretchLastSection(true);
    const int rows = qMax(minRows, view->model()->rowCount());
    const int h = view->horizontalHeader()->sizeHint().height() + rows * view->verticalHeader()->defaultSectionSize()
                  + 2 * view->frameWidth() + (view->horizontalScrollBar()->isVisible() ? view->horizontalScrollBar()->height() : 0) + 4;
    view->setFixedHeight(h);
}

// ------------------------------------------------------------------ PageView
PageView::PageView(const QString &title, const QString &subtitle, QWidget *parent) : QScrollArea(parent)
{
    setObjectName(QStringLiteral("pageScroll"));
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    auto *inner = new QWidget;
    inner->setObjectName(QStringLiteral("page"));
    auto *outer = new QVBoxLayout(inner);
    outer->setContentsMargins(40, 32, 40, 48);
    outer->setSpacing(24);
    auto *head = new QVBoxLayout;
    head->setSpacing(6);
    head->addWidget(Ui::label(title, QStringLiteral("pageTitle")));
    m_subtitle = Ui::label(subtitle, QStringLiteral("pageSubtitle"));
    head->addWidget(m_subtitle);
    outer->addLayout(head);
    m_body = new QVBoxLayout;
    m_body->setSpacing(24);
    outer->addLayout(m_body);
    outer->addStretch(1);
    setWidget(inner);
}

void PageView::setSubtitle(const QString &text) { m_subtitle->setText(text); }

// ------------------------------------------------------------------ TodoList
TodoList::TodoList(QWidget *parent) : QFrame(parent)
{
    setObjectName(QStringLiteral("card"));
    setAttribute(Qt::WA_StyledBackground, true);
    m_rows = new QVBoxLayout(this);
    m_rows->setContentsMargins(20, 4, 20, 4);
    m_rows->setSpacing(0);
}

void TodoList::setItems(const QVector<TodoItem> &items, const QString &emptyText)
{
    Ui::clearLayout(m_rows);
    if (items.isEmpty()) {
        auto *empty = Ui::label(emptyText, QStringLiteral("muted"));
        empty->setContentsMargins(0, 14, 0, 14);
        m_rows->addWidget(empty);
    }
    for (int i = 0; i < items.size(); ++i) {
        const TodoItem t = items.at(i);
        auto *row = new QFrame;
        if (i + 1 < items.size())
            row->setStyleSheet(QStringLiteral("QFrame{border-bottom:1px solid #D9E0E8;} QLabel,QPushButton{border:0;}"));
        auto *l = new QHBoxLayout(row);
        l->setContentsMargins(0, 14, 0, 14);
        l->setSpacing(14);
        auto *dot = new QLabel;
        dot->setFixedSize(10, 10);
        dot->setStyleSheet(QStringLiteral("background:%1;border-radius:5px;border:0;")
                               .arg((t.urgent ? Theme::Coral : Theme::Amber).name()));
        dot->setAccessibleName(t.urgent ? QStringLiteral("Urgent") : QStringLiteral("To do"));
        auto *dotBox = new QVBoxLayout;
        dotBox->setContentsMargins(0, 6, 0, 0);
        dotBox->addWidget(dot);
        dotBox->addStretch(1);
        l->addLayout(dotBox);
        auto *text = new QVBoxLayout;
        text->setSpacing(2);
        auto *title = Ui::label(t.title);
        title->setStyleSheet(QStringLiteral("font-weight:600;border:0;"));
        text->addWidget(title);
        auto *detail = Ui::label(t.detail, QStringLiteral("muted"));
        detail->setStyleSheet(QStringLiteral("border:0;font-size:14px;"));
        text->addWidget(detail);
        l->addLayout(text, 1);
        auto *go = Ui::button(t.action, QStringLiteral("link"));
        connect(go, &QPushButton::clicked, this, [this, t] { emit activated(t); });
        l->addWidget(go, 0, Qt::AlignTop);
        m_rows->addWidget(row);
    }
}

// ------------------------------------------------------------------ Timeline
Timeline::Timeline(QWidget *parent) : QWidget(parent)
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(16, 0, 0, 0);
    m_layout->setSpacing(14);
    setStyleSheet(QStringLiteral("Timeline { border-left: 2px solid #C3CDD8; }"));
    setAttribute(Qt::WA_StyledBackground, true);
}

void Timeline::setActivities(const QVector<Activity> &items, bool showWho, int max)
{
    Ui::clearLayout(m_layout);
    if (items.isEmpty())
        m_layout->addWidget(Ui::label(QStringLiteral("No activity yet."), QStringLiteral("muted")));
    const QLocale en(QLocale::English);
    int n = 0;
    for (const auto &a : items) {
        if (n++ >= max)
            break;
        auto *box = new QVBoxLayout;
        box->setSpacing(2);
        QString when = en.toString(a.at, QStringLiteral("d MMM, HH:mm"));
        QString who = showWho && !a.staffName.isEmpty() ? a.staffName : teamDisplayName(teamFromKey(a.team));
        auto *meta = Ui::label(QStringLiteral("%1, %2").arg(when, who), QStringLiteral("muted"));
        meta->setStyleSheet(QStringLiteral("font-size:13px;"));
        box->addWidget(meta);
        box->addWidget(Ui::label(a.summary));
        m_layout->addLayout(box);
    }
}

// ------------------------------------------------------------------ BarChart
BarChart::BarChart(QWidget *parent) : QWidget(parent) { setMinimumHeight(120); }

void BarChart::setValues(const QVector<int> &values, const QStringList &labels)
{
    m_values = values;
    m_labels = labels;
    QStringList parts;
    for (int i = 0; i < values.size(); ++i)
        parts << QStringLiteral("%1: %2").arg(labels.value(i)).arg(values.at(i));
    setAccessibleDescription(QStringLiteral("Completed tasks per day. ") + parts.join(QStringLiteral(", ")));
    setToolTip(parts.join(QLatin1Char('\n')));
    update();
}

void BarChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int n = m_values.size();
    if (n == 0)
        return;
    int maxV = 1;
    for (int v : m_values)
        maxV = qMax(maxV, v);
    const int labelH = 18, valueH = 16;
    const double slot = double(width()) / n;
    const double barW = qMin(28.0, slot * 0.6);
    const int chartH = height() - labelH - valueH;
    QFont small = font();
    small.setPointSizeF(font().pointSizeF() * 0.8);
    p.setFont(small);
    for (int i = 0; i < n; ++i) {
        const double h = chartH * double(m_values.at(i)) / maxV;
        const double x = slot * i + (slot - barW) / 2;
        const double y = valueH + chartH - h;
        p.setPen(Qt::NoPen);
        p.setBrush(i == n - 1 ? Theme::Brass : Theme::Night);
        if (m_values.at(i) > 0)
            p.drawRoundedRect(QRectF(x, y, barW, h), 3, 3);
        p.setPen(Theme::Muted);
        p.drawText(QRectF(slot * i, y - valueH, slot, valueH), Qt::AlignCenter, QString::number(m_values.at(i)));
        p.drawText(QRectF(slot * i, height() - labelH, slot, labelH), Qt::AlignCenter, m_labels.value(i));
    }
    p.setPen(QPen(Theme::Line, 1));
    p.drawLine(QPointF(0, valueH + chartH + 0.5), QPointF(width(), valueH + chartH + 0.5));
}
