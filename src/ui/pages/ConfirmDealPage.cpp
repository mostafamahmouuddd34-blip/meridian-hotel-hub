#include "ui/pages/ConfirmDealPage.h"
#include "ui/Theme.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QTableView>

ConfirmDealPage::ConfirmDealPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Confirm deal"),
               QStringLiteral("When the client accepts, confirm the deal. It goes to the Manager (invoice) and Operations (book in GTBeds)."),
               parent),
      m_ctx(ctx)
{
    auto *card = Ui::card(QStringLiteral("cardHighlight"));
    auto *l = new QVBoxLayout(card);
    l->setContentsMargins(22, 18, 22, 18);
    l->setSpacing(10);
    m_event = new QComboBox;
    m_event->setMinimumWidth(420);
    l->addWidget(Ui::field(QStringLiteral("Quoted event"), m_event));
    m_summary = Ui::label(QString(), QStringLiteral("muted"));
    l->addWidget(m_summary);
    m_lines = new RowTableModel({QStringLiteral("Hotel"), QStringLiteral("Room and board"), QStringLiteral("Rooms"),
                                 QStringLiteral("Client rate"), QStringLiteral("Markup"), QStringLiteral("Line total")},
                                this);
    m_lines->setRightAligned({2, 3, 4, 5});
    l->addWidget(Ui::table(m_lines, true));
    m_total = Ui::label(QString());
    m_total->setStyleSheet(QStringLiteral("font-size:17px;font-weight:600;"));
    l->addWidget(m_total, 0, Qt::AlignRight);
    m_message = Ui::label(QString());
    m_message->setVisible(false);
    l->addWidget(m_message);
    auto *row = new QHBoxLayout;
    row->addStretch(1);
    m_confirmBtn = Ui::button(QStringLiteral("Confirm deal, send to Manager and Operations"), QStringLiteral("primary"));
    row->addWidget(m_confirmBtn);
    l->addLayout(row);
    body()->addWidget(card);

    body()->addWidget(Ui::label(QStringLiteral("Hotels Operations could not book"), QStringLiteral("sectionTitle")));
    m_failed = new QVBoxLayout;
    m_failed->setSpacing(12);
    body()->addLayout(m_failed);

    body()->addWidget(Ui::label(QStringLiteral("Booking progress of confirmed deals"), QStringLiteral("sectionTitle")));
    m_progress = new RowTableModel({QStringLiteral("Event"), QStringLiteral("Hotel"), QStringLiteral("Rooms"), QStringLiteral("Status")}, this);
    m_progress->setRightAligned({2});
    body()->addWidget(Ui::table(m_progress, true));

    connect(m_event, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_loading)
            Ui::guarded(this, [this] { loadEvent(); });
    });
    connect(m_confirmBtn, &QPushButton::clicked, this, &ConfirmDealPage::confirm);
}

void ConfirmDealPage::refresh()
{
    const int keep = m_event->currentData().toInt();
    const auto events = m_ctx.quotes->eventsWithOptions();
    m_loading = true;
    m_event->clear();
    for (const auto &e : events)
        if (e.status == EventStatus::Quoted || e.status == EventStatus::OptionsSubmitted)
            m_event->addItem(QStringLiteral("%1  (%2, %3)").arg(e.name, e.clientName, EventStatus::label(e.status)), e.id);
    m_loading = false;
    const int idx = m_event->findData(keep);
    m_event->setCurrentIndex(idx >= 0 ? idx : 0);
    loadEvent();

    // Failed bookings -> offer an alternative
    Ui::clearLayout(m_failed);
    QHash<int, Event> byId;
    for (const auto &e : events)
        byId.insert(e.id, e);
    QVector<RowTableModel::Row> progress;
    for (const auto &s : m_ctx.quotes->bookingStates(0)) {
        const Event e = byId.value(s.eventId);
        // skip cancelled bookings and bookings of events that are no longer listed (cancelled events)
        if (s.status != QLatin1String("cancelled") && byId.contains(s.eventId)) {
            RowTableModel::Row r;
            r.cells = {e.name, s.hotel, s.rooms,
                       s.status == QLatin1String("to_book")     ? QStringLiteral("Operations is booking")
                       : s.status == QLatin1String("confirmed") ? QStringLiteral("Booked in GTBeds")
                                                                : QStringLiteral("Not available")};
            r.colors.insert(3, s.status == QLatin1String("confirmed") ? Theme::Green
                               : s.status == QLatin1String("failed")  ? Theme::RedText
                                                                      : Theme::Brass);
            progress << r;
        }
        if (s.status != QLatin1String("failed"))
            continue;
        auto *c = Ui::card(QStringLiteral("alertCard"));
        auto *cl = new QVBoxLayout(c);
        cl->setContentsMargins(18, 14, 18, 14);
        cl->setSpacing(8);
        cl->addWidget(Ui::label(QStringLiteral("%1: %2 (%3 rooms) is not available in GTBeds. %4")
                                    .arg(e.name, s.hotel).arg(s.rooms).arg(s.note)));
        auto *row = new QHBoxLayout;
        auto *alt = new QComboBox;
        for (const auto &o : m_ctx.quotes->submittedOptions(s.eventId))
            if (o.id != s.optionId)
                alt->addItem(QStringLiteral("%1 %2, %3, net %4, %5 rooms")
                                 .arg(o.hotel, Theme::stars(o.stars), o.roomType, Theme::money(o.netRate, 2))
                                 .arg(o.roomsAvailable),
                             o.id);
        auto *markup = new QDoubleSpinBox;
        markup->setRange(0, 500);
        markup->setSuffix(QStringLiteral(" % markup"));
        markup->setValue(15);
        auto *go = Ui::button(QStringLiteral("Offer alternative"), QStringLiteral("urgent"));
        row->addWidget(alt, 1);
        row->addWidget(markup);
        row->addWidget(go);
        cl->addLayout(row);
        if (alt->count() == 0) {
            alt->addItem(QStringLiteral("No other submitted options. Ask Operations to add more."), 0);
            go->setEnabled(false);
        }
        const int bookingId = s.id;
        connect(go, &QPushButton::clicked, this, [this, bookingId, alt, markup] {
            const int optionId = alt->currentData().toInt();
            if (!Ui::confirm(this, QStringLiteral("Offer alternative"),
                             QStringLiteral("Replace the unavailable hotel with %1? Operations will be asked to book it, "
                                            "and the client invoice is updated.").arg(alt->currentText()),
                             QStringLiteral("Replace hotel")))
                return;
            if (Ui::guarded(this, [&] { m_ctx.quotes->offerAlternative(bookingId, optionId, markup->value()); })) {
                Ui::guarded(this, [this] { refresh(); });
                emit dataChanged();
            }
        });
        m_failed->addWidget(c);
    }
    if (m_failed->count() == 0)
        m_failed->addWidget(Ui::label(QStringLiteral("None. Every confirmed hotel is booked or being booked."), QStringLiteral("muted")));
    m_progress->setRows(progress);
}

void ConfirmDealPage::focusEvent(int eventId)
{
    const int idx = m_event->findData(eventId);
    if (idx >= 0)
        m_event->setCurrentIndex(idx);
}

void ConfirmDealPage::loadEvent()
{
    m_message->setVisible(false);
    m_quote = Quotation{};
    m_current = Event{};
    const int id = m_event->currentData().toInt();
    if (id == 0) {
        m_summary->setText(QStringLiteral("No quoted events waiting for the client's answer."));
        m_lines->setRows({});
        m_total->clear();
        m_confirmBtn->setEnabled(false);
        return;
    }
    m_current = m_ctx.events->event(id);
    m_quote = m_ctx.quotes->currentQuotation(id);
    QVector<RowTableModel::Row> rows;
    for (const auto &l : m_quote.lines) {
        RowTableModel::Row r;
        r.cells = {QStringLiteral("%1  %2").arg(l.hotel, Theme::stars(l.stars)), QStringLiteral("%1, %2").arg(l.roomType, l.board),
                   l.rooms, Theme::money(l.clientRate, 2), Theme::percent(l.markupPct),
                   Theme::money(Pricing::lineSell(l.clientRate, l.rooms, m_current.nights()))};
        rows << r;
    }
    m_lines->setRows(rows);
    const auto t = Pricing::totals(m_quote.lines, m_current.nights());
    if (m_quote.id == 0) {
        m_summary->setText(QStringLiteral("%1. No quotation saved yet: build it on the Quotations page first.").arg(m_current.clientName));
        m_total->clear();
        m_confirmBtn->setEnabled(false);
        return;
    }
    m_summary->setText(QStringLiteral("%1. Quotation #%2, %3. %4 nights, %5 rooms.")
                           .arg(m_current.clientName)
                           .arg(m_quote.id)
                           .arg(m_quote.status == QLatin1String("sent") ? QStringLiteral("sent ") + Theme::date(m_quote.sentAt.date())
                                                                        : QStringLiteral("not marked as sent yet"))
                           .arg(m_current.nights())
                           .arg(t.rooms));
    m_total->setText(QStringLiteral("Client total %1   ·   margin %2").arg(Theme::money(t.sell), Theme::percent(t.marginPct())));
    m_confirmBtn->setEnabled(true);
}

void ConfirmDealPage::confirm()
{
    if (m_quote.id == 0)
        return;
    if (!Ui::confirm(this, QStringLiteral("Confirm deal"),
                     QStringLiteral("%1 accepted quotation #%2 for %3? This creates the client invoice for the Manager and "
                                    "asks Operations to book the hotels in GTBeds.")
                         .arg(m_current.clientName)
                         .arg(m_quote.id)
                         .arg(m_current.name),
                     QStringLiteral("Confirm deal")))
        return;
    const QString name = m_current.name;
    if (Ui::guarded(this, [&] { m_ctx.quotes->confirmDeal(m_quote.id); })) {
        Ui::guarded(this, [this] { refresh(); });
        Ui::showInfo(this, QStringLiteral("Deal confirmed"),
                     QStringLiteral("Deal confirmed for %1. The Manager and Operations have it now.").arg(name));
        emit dataChanged();
    }
}
