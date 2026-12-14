#include "ui/pages/OpsDashboardPage.h"
#include "ui/TableModels.h"
#include "ui/Theme.h"
#include <QHBoxLayout>
#include <QLocale>
#include <QTableView>

namespace {
// The "who does what" strip from the design; Operations steps are highlighted.
QWidget *flowStrip()
{
    auto *strip = Ui::card();
    auto *row = new QHBoxLayout(strip);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    const struct { const char *who; const char *what; const char *detail; bool mine; } steps[] = {
        {"Manager", "Send the event", "Client, dates, rooms and budget", false},
        {"You, Operations", "Submit hotel options", "From GTBeds B2B, with net prices", true},
        {"Sales", "Close the deal", "Quote the client, then confirm the deal", false},
        {"You, Operations", "Book in GTBeds", "Record booking and hotel confirmations", true},
        {"Manager", "Settle the money", "Collect, pay GTBeds, watch profit", false},
    };
    for (const auto &s : steps) {
        auto *cell = new QFrame;
        cell->setAttribute(Qt::WA_StyledBackground, true);
        cell->setStyleSheet(s.mine ? QStringLiteral("QFrame{background:#0F2236;} QLabel{color:#FFFFFF;}")
                                   : QStringLiteral("QFrame{background:#FFFFFF;}"));
        auto *l = new QVBoxLayout(cell);
        l->setContentsMargins(18, 16, 18, 16);
        l->setSpacing(4);
        auto *who = Ui::label(QString::fromUtf8(s.who));
        who->setStyleSheet(s.mine ? QStringLiteral("color:#D9B45A;font-size:13px;font-weight:600;")
                                  : QStringLiteral("color:#4A5A6E;font-size:13px;font-weight:600;"));
        auto *what = Ui::label(QString::fromUtf8(s.what));
        what->setStyleSheet(QStringLiteral("font-size:17px;font-weight:700;"));
        auto *detail = Ui::label(QString::fromUtf8(s.detail));
        detail->setStyleSheet(s.mine ? QStringLiteral("color:#DCE4EE;font-size:13px;") : QStringLiteral("color:#4A5A6E;font-size:13px;"));
        l->addWidget(who);
        l->addWidget(what);
        l->addWidget(detail);
        l->addStretch(1);
        row->addWidget(cell, 1);
    }
    return strip;
}
}

OpsDashboardPage::OpsDashboardPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Operations dashboard"), QString(), parent), m_ctx(ctx)
{
    body()->addWidget(flowStrip());

    auto *split = new QHBoxLayout;
    split->setSpacing(28);
    auto *left = new QVBoxLayout;
    left->setSpacing(8);
    left->addWidget(Ui::label(QStringLiteral("Operations to-do"), QStringLiteral("sectionTitle")));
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

    body()->addWidget(Ui::label(QStringLiteral("Hotel options by event"), QStringLiteral("sectionTitle")));
    body()->addWidget(Ui::label(QStringLiteral("Add what you find in GTBeds B2B, then submit the event to Sales"), QStringLiteral("brassNote")));
    m_events = new QVBoxLayout;
    m_events->setSpacing(16);
    body()->addLayout(m_events);

    connect(m_todo, &TodoList::activated, this, [this](const TodoItem &t) { emit navigate(t.target, t.eventId); });
}

void OpsDashboardPage::refresh()
{
    const QDate today = QDate::currentDate();
    const auto todo = m_ctx.options->todo(today);
    int newEvents = 0, toBook = 0;
    for (const auto &t : todo) {
        if (t.target == Page::AddOptions && t.title.startsWith(QLatin1String("New event"))) ++newEvents;
        if (t.target == Page::Bookings) ++toBook;
    }
    setSubtitle(QStringLiteral("%1. %2 new event(s) to source and %3 confirmed deal(s) to book.")
                    .arg(QLocale(QLocale::English).toString(today, QStringLiteral("dddd d MMMM")))
                    .arg(newEvents)
                    .arg(toBook));
    m_todo->setItems(todo, QStringLiteral("Nothing to do right now."));
    m_timeline->setActivities(m_ctx.team->recentActivity(8), false, 6);

    Ui::clearLayout(m_events);
    for (const auto &e : m_ctx.options->eventsNeedingOptions()) {
        const bool draft = e.status == EventStatus::Sent || e.draftOptions > 0;
        auto *c = Ui::card(draft ? QStringLiteral("cardHighlight") : QStringLiteral("card"));
        auto *l = new QVBoxLayout(c);
        l->setContentsMargins(22, 18, 22, 18);
        l->setSpacing(10);

        auto *head = new QHBoxLayout;
        auto *titles = new QVBoxLayout;
        titles->setSpacing(4);
        auto *name = Ui::label(e.name);
        name->setStyleSheet(QStringLiteral("font-size:20px;font-weight:600;"));
        titles->addWidget(name);
        titles->addWidget(Ui::label(QStringLiteral("%1. %2. Due %3.").arg(e.clientName, e.summaryLine(), Theme::shortDate(e.optionsDue)),
                                    QStringLiteral("muted")));
        head->addLayout(titles, 1);
        if (e.status == EventStatus::DealConfirmed)
            head->addWidget(Ui::chip(QStringLiteral("Deal confirmed, book it"), QStringLiteral("urgent")), 0, Qt::AlignTop);
        else if (draft)
            head->addWidget(Ui::chip(QStringLiteral("Draft, not sent to Sales"), QStringLiteral("draft")), 0, Qt::AlignTop);
        else
            head->addWidget(Ui::chip(QStringLiteral("Submitted to Sales"), QStringLiteral("ok")), 0, Qt::AlignTop);
        l->addLayout(head);

        const auto options = m_ctx.options->options(e.id);
        if (!options.isEmpty()) {
            auto *model = new RowTableModel({QStringLiteral("Hotel"), QStringLiteral("Room and board"), QStringLiteral("Net / night"),
                                             QStringLiteral("Rooms"), QStringLiteral("Valid until"), QStringLiteral("GTBeds ref"),
                                             QStringLiteral("State")},
                                            c);
            model->setRightAligned({2, 3});
            QVector<RowTableModel::Row> rows;
            for (const auto &o : options) {
                RowTableModel::Row r;
                r.id = o.id;
                r.cells = {QStringLiteral("%1  %2, %3 km").arg(o.hotel, Theme::stars(o.stars)).arg(o.distanceKm, 0, 'f', 1),
                           QStringLiteral("%1, %2").arg(o.roomType, o.board), Theme::money(o.netRate, 2), o.roomsAvailable,
                           Theme::date(o.validUntil), o.gtbedsRef, o.submitted ? QStringLiteral("Submitted") : QStringLiteral("Draft")};
                r.colors.insert(2, Theme::Brass);
                r.colors.insert(5, Theme::Brass);
                if (o.validUntil.isValid() && today.daysTo(o.validUntil) <= 2)
                    r.colors.insert(4, Theme::RedText);
                r.colors.insert(6, o.submitted ? Theme::Green : Theme::Brass);
                rows << r;
            }
            model->setRows(rows);
            l->addWidget(Ui::table(model, true));
        } else {
            l->addWidget(Ui::label(QStringLiteral("No hotel options yet."), QStringLiteral("muted")));
        }

        auto *actions = new QHBoxLayout;
        actions->addStretch(1);
        const int id = e.id;
        if (e.status == EventStatus::DealConfirmed) {
            auto *book = Ui::button(QStringLiteral("Deal confirmed, book now"), QStringLiteral("urgent"));
            connect(book, &QPushButton::clicked, this, [this, id] { emit navigate(Page::Bookings, id); });
            actions->addWidget(book);
        }
        auto *edit = Ui::button(QStringLiteral("Add or edit options"));
        connect(edit, &QPushButton::clicked, this, [this, id] { emit navigate(Page::AddOptions, id); });
        actions->addWidget(edit);
        if (e.draftOptions > 0) {
            auto *submit = Ui::button(QStringLiteral("Submit %1 option(s) to Sales").arg(e.draftOptions), QStringLiteral("primary"));
            connect(submit, &QPushButton::clicked, this, [this, id, name = e.name] {
                if (!Ui::confirm(this, QStringLiteral("Submit to Sales"),
                                 QStringLiteral("Send the draft options for %1 to Sales? They can no longer be edited afterwards.").arg(name),
                                 QStringLiteral("Submit to Sales")))
                    return;
                if (Ui::guarded(this, [&] { m_ctx.options->submitToSales(id); }))
                    Ui::guarded(this, [this] { refresh(); });
            });
            actions->addWidget(submit);
        }
        l->addLayout(actions);
        m_events->addWidget(c);
    }
    if (m_events->count() == 0)
        m_events->addWidget(Ui::label(QStringLiteral("No open events."), QStringLiteral("muted")));
}
