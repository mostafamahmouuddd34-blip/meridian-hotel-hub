#include "ui/pages/SalesDashboardPage.h"
#include "ui/TableModels.h"
#include "ui/Theme.h"
#include <QHBoxLayout>
#include <QLocale>
#include <QTableView>

SalesDashboardPage::SalesDashboardPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Sales dashboard"), QString(), parent), m_ctx(ctx)
{
    auto *split = new QHBoxLayout;
    split->setSpacing(28);
    auto *left = new QVBoxLayout;
    left->setSpacing(8);
    left->addWidget(Ui::label(QStringLiteral("Sales to-do"), QStringLiteral("sectionTitle")));
    m_todo = new TodoList;
    left->addWidget(m_todo);
    left->addStretch(1);
    split->addLayout(left, 3);
    auto *right = new QVBoxLayout;
    right->setSpacing(8);
    right->addWidget(Ui::label(QStringLiteral("Latest activity"), QStringLiteral("sectionTitle")));
    m_timeline = new Timeline;
    right->addWidget(m_timeline);
    right->addStretch(1);
    split->addLayout(right, 2);
    body()->addLayout(split);

    body()->addWidget(Ui::label(QStringLiteral("Events with hotel options"), QStringLiteral("sectionTitle")));
    body()->addWidget(Ui::label(QStringLiteral("Net rates come from GTBeds via Operations. Add your markup on the Quotations page."),
                                QStringLiteral("brassNote")));
    m_events = new QVBoxLayout;
    m_events->setSpacing(16);
    body()->addLayout(m_events);

    connect(m_todo, &TodoList::activated, this, [this](const TodoItem &t) { emit navigate(t.target, t.eventId); });
}

void SalesDashboardPage::refresh()
{
    const QDate today = QDate::currentDate();
    const auto todo = m_ctx.quotes->todo(today);
    setSubtitle(QStringLiteral("%1. %2 item(s) need you.")
                    .arg(QLocale(QLocale::English).toString(today, QStringLiteral("dddd d MMMM")))
                    .arg(todo.size()));
    m_todo->setItems(todo, QStringLiteral("Nothing to do right now. New events appear here once Operations submits options."));
    m_timeline->setActivities(m_ctx.team->recentActivity(8), false, 6);

    Ui::clearLayout(m_events);
    for (const auto &e : m_ctx.quotes->eventsWithOptions()) {
        const bool open = e.status == EventStatus::OptionsSubmitted || e.status == EventStatus::Quoted;
        auto *c = Ui::card(e.status == EventStatus::OptionsSubmitted ? QStringLiteral("cardHighlight") : QStringLiteral("card"));
        auto *l = new QVBoxLayout(c);
        l->setContentsMargins(22, 18, 22, 18);
        l->setSpacing(10);
        auto *head = new QHBoxLayout;
        auto *titles = new QVBoxLayout;
        auto *name = Ui::label(e.name);
        name->setStyleSheet(QStringLiteral("font-size:20px;font-weight:600;"));
        titles->addWidget(name);
        titles->addWidget(Ui::label(QStringLiteral("%1. %2.").arg(e.clientName, e.summaryLine()), QStringLiteral("muted")));
        head->addLayout(titles, 1);
        QString tone = QStringLiteral("info");
        if (e.status == EventStatus::OptionsSubmitted) tone = QStringLiteral("draft");
        if (e.status == EventStatus::DealConfirmed || e.status == EventStatus::Booked) tone = QStringLiteral("ok");
        head->addWidget(Ui::chip(EventStatus::label(e.status), tone), 0, Qt::AlignTop);
        l->addLayout(head);

        if (open) {
            auto *model = new RowTableModel({QStringLiteral("Hotel"), QStringLiteral("Room and board"), QStringLiteral("Distance"),
                                             QStringLiteral("Net / night"), QStringLiteral("Rooms available"),
                                             QStringLiteral("Rate valid until"), QStringLiteral("Cancellation")},
                                            c);
            model->setRightAligned({2, 3, 4});
            QVector<RowTableModel::Row> rows;
            for (const auto &o : m_ctx.quotes->submittedOptions(e.id)) {
                RowTableModel::Row r;
                r.id = o.id;
                r.cells = {QStringLiteral("%1  %2").arg(o.hotel, Theme::stars(o.stars)), QStringLiteral("%1, %2").arg(o.roomType, o.board),
                           QStringLiteral("%1 km").arg(o.distanceKm, 0, 'f', 1), Theme::money(o.netRate, 2), o.roomsAvailable,
                           Theme::date(o.validUntil), o.cancellation};
                r.colors.insert(3, Theme::Brass);
                if (o.validUntil.isValid() && today.daysTo(o.validUntil) <= 2)
                    r.colors.insert(5, Theme::RedText);
                rows << r;
            }
            model->setRows(rows);
            l->addWidget(Ui::table(model, true));
        } else {
            QStringList states;
            for (const auto &s : m_ctx.quotes->bookingStates(e.id)) {
                if (s.status == QLatin1String("cancelled"))
                    continue;
                const QString st = s.status == QLatin1String("to_book") ? QStringLiteral("being booked")
                                   : s.status == QLatin1String("confirmed") ? QStringLiteral("booked")
                                                                            : QStringLiteral("NOT AVAILABLE");
                states << QStringLiteral("%1 (%2 rooms): %3").arg(s.hotel).arg(s.rooms).arg(st);
            }
            l->addWidget(Ui::label(states.isEmpty() ? QStringLiteral("Deal confirmed.") : states.join(QStringLiteral("  ·  ")),
                                   QStringLiteral("muted")));
        }

        auto *actions = new QHBoxLayout;
        actions->addStretch(1);
        const int id = e.id;
        if (open) {
            auto *quote = Ui::button(e.status == EventStatus::Quoted ? QStringLiteral("Edit quotation") : QStringLiteral("Build quotation"),
                                     e.status == EventStatus::Quoted ? QString() : QStringLiteral("primary"));
            connect(quote, &QPushButton::clicked, this, [this, id] { emit navigate(Page::Quotations, id); });
            actions->addWidget(quote);
        }
        if (e.status == EventStatus::Quoted) {
            auto *confirm = Ui::button(QStringLiteral("Confirm deal"), QStringLiteral("primary"));
            connect(confirm, &QPushButton::clicked, this, [this, id] { emit navigate(Page::ConfirmDeals, id); });
            actions->addWidget(confirm);
        }
        if (actions->count() > 1)
            l->addLayout(actions);
        else
            delete actions;
        m_events->addWidget(c);
    }
    if (m_events->count() == 0)
        m_events->addWidget(Ui::label(QStringLiteral("No events yet. Operations has not submitted any options."), QStringLiteral("muted")));
}
