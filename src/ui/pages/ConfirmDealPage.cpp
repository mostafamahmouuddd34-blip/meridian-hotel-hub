#include "ui/pages/ConfirmDealPage.h"
#include "ui/Theme.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QSpinBox>
#include <QTableView>

namespace {
QString datesText(const QDate &in, const QDate &out)
{
    return QStringLiteral("%1 to %2 (%3 nights)").arg(Theme::shortDate(in), Theme::shortDate(out)).arg(in.daysTo(out));
}

// What the client finally accepted: which hotels, how many rooms, which nights, markup.
class EditDealDialog : public QDialog {
public:
    EditDealDialog(AppContext &ctx, const Event &ev, const Quotation &quote, QWidget *parent)
        : QDialog(parent), m_ctx(ctx), m_event(ev), m_notes(quote.notes)
    {
        setWindowTitle(QStringLiteral("Edit the deal"));
        setMinimumWidth(1100);
        auto *l = new QVBoxLayout(this);
        l->setContentsMargins(24, 20, 24, 20);
        l->setSpacing(12);
        l->addWidget(Ui::label(QStringLiteral("Edit what %1 accepted").arg(ev.clientName), QStringLiteral("sectionTitle")));
        l->addWidget(Ui::label(QStringLiteral("Tick the hotels the client takes. Each hotel can have its own rooms and dates "
                                              "within the event (%1). Untick a hotel the client does not want.")
                                   .arg(datesText(ev.checkIn, ev.checkOut)),
                               QStringLiteral("muted")));

        auto *grid = new QGridLayout;
        grid->setHorizontalSpacing(14);
        grid->setVerticalSpacing(10);
        const QStringList heads{QStringLiteral("Hotel"), QStringLiteral("Rooms"), QStringLiteral("Check-in"),
                                QStringLiteral("Check-out"), QStringLiteral("Markup"), QStringLiteral("Client rate"),
                                QStringLiteral("Line total")};
        for (int c = 0; c < heads.size(); ++c)
            grid->addWidget(Ui::label(heads.at(c), QStringLiteral("muted")), 0, c, c >= 5 ? Qt::AlignRight : Qt::AlignLeft);

        double defaultMarkup = 15;
        if (!quote.lines.isEmpty())
            defaultMarkup = quote.lines.first().markupPct;
        int r = 1;
        for (const auto &o : ctx.quotes->submittedOptions(ev.id)) {
            Row row;
            row.option = o;
            QuotationLine existing;
            for (const auto &ql : quote.lines)
                if (ql.optionId == o.id)
                    existing = ql;
            row.include = new QCheckBox(QStringLiteral("%1  %2\n%3, %4").arg(o.hotel, Theme::stars(o.stars), o.roomType, o.board));
            row.include->setChecked(existing.optionId != 0);
            row.rooms = new QSpinBox;
            row.rooms->setRange(1, qMax(1, qMax(o.roomsAvailable, existing.rooms)));
            row.rooms->setValue(existing.optionId ? existing.rooms : qMax(1, qMin(o.roomsAvailable, ev.rooms)));
            row.rooms->setSuffix(QStringLiteral(" of %1").arg(o.roomsAvailable));
            row.in = dateEdit(existing.checkIn.isValid() ? existing.checkIn : ev.checkIn);
            row.out = dateEdit(existing.checkOut.isValid() ? existing.checkOut : ev.checkOut);
            row.markup = new QDoubleSpinBox;
            row.markup->setRange(0, 500);
            row.markup->setDecimals(1);
            row.markup->setSuffix(QStringLiteral(" %"));
            row.markup->setValue(existing.optionId ? existing.markupPct : defaultMarkup);
            row.rate = Ui::label(QString());
            row.total = Ui::label(QString());
            grid->addWidget(row.include, r, 0);
            grid->addWidget(row.rooms, r, 1);
            grid->addWidget(row.in, r, 2);
            grid->addWidget(row.out, r, 3);
            grid->addWidget(row.markup, r, 4);
            row.rate->setMinimumWidth(90);
            row.total->setMinimumWidth(90);
            row.rate->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            row.total->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            grid->addWidget(row.rate, r, 5);
            grid->addWidget(row.total, r, 6);
            m_rows << row;
            ++r;
        }
        grid->setColumnStretch(0, 1);
        l->addLayout(grid);

        m_total = Ui::label(QString());
        m_total->setStyleSheet(QStringLiteral("font-size:17px;font-weight:600;"));
        m_total->setMinimumWidth(420);
        m_total->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        l->addWidget(m_total, 0, Qt::AlignRight);
        m_message = Ui::label(QString());
        m_message->setVisible(false);
        l->addWidget(m_message);

        auto *buttons = new QHBoxLayout;
        buttons->addStretch(1);
        auto *cancel = Ui::button(QStringLiteral("Cancel"));
        auto *save = Ui::button(QStringLiteral("Save changes"), QStringLiteral("primary"));
        buttons->addWidget(cancel);
        buttons->addWidget(save);
        l->addLayout(buttons);

        for (const auto &row : m_rows) {
            connect(row.include, &QCheckBox::toggled, this, [this] { recalc(); });
            connect(row.rooms, &QSpinBox::valueChanged, this, [this] { recalc(); });
            connect(row.markup, &QDoubleSpinBox::valueChanged, this, [this] { recalc(); });
            connect(row.in, &QDateEdit::dateChanged, this, [this] { recalc(); });
            connect(row.out, &QDateEdit::dateChanged, this, [this] { recalc(); });
        }
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        connect(save, &QPushButton::clicked, this, [this] { saveChanges(); });
        save->setDefault(true);
        recalc();
        adjustSize();
    }

private:
    struct Row {
        HotelOption option;
        QCheckBox *include;
        QSpinBox *rooms;
        QDateEdit *in, *out;
        QDoubleSpinBox *markup;
        QLabel *rate, *total;
    };

    QDateEdit *dateEdit(const QDate &d)
    {
        auto *e = new QDateEdit(d);
        e->setCalendarPopup(true);
        e->setDisplayFormat(QStringLiteral("d MMM yyyy"));
        e->setDateRange(m_event.checkIn, m_event.checkOut);
        return e;
    }

    void recalc()
    {
        double sum = 0;
        int rooms = 0;
        for (const auto &row : m_rows) {
            const bool on = row.include->isChecked();
            for (QWidget *w : {static_cast<QWidget *>(row.rooms), static_cast<QWidget *>(row.in), static_cast<QWidget *>(row.out),
                               static_cast<QWidget *>(row.markup)})
                w->setEnabled(on);
            const double rate = Pricing::clientRate(row.option.netRate, row.markup->value());
            const int nights = qMax(0, static_cast<int>(row.in->date().daysTo(row.out->date())));
            const double line = Pricing::lineSell(rate, row.rooms->value(), nights);
            row.rate->setText(on ? Theme::money(rate, 2) : QStringLiteral("—"));
            row.total->setText(on ? (nights > 0 ? Theme::money(line) : QStringLiteral("check dates")) : QStringLiteral("—"));
            if (on) {
                sum += line;
                rooms += row.rooms->value();
            }
        }
        m_total->setText(QStringLiteral("%1 rooms   ·   Client total %2").arg(rooms).arg(Theme::money(sum)));
    }

    void saveChanges()
    {
        QVector<QuoteLineInput> inputs;
        for (const auto &row : m_rows) {
            if (!row.include->isChecked())
                continue;
            if (row.out->date() <= row.in->date()) {
                Ui::setMessage(m_message, QStringLiteral("%1: check-out must be after check-in.").arg(row.option.hotel), false);
                return;
            }
            inputs << QuoteLineInput{row.option.id, row.rooms->value(), row.markup->value(), row.in->date(), row.out->date()};
        }
        if (inputs.isEmpty()) {
            Ui::setMessage(m_message, QStringLiteral("Tick at least one hotel."), false);
            return;
        }
        if (Ui::guarded(this, [&] { m_ctx.quotes->saveQuotation(m_event.id, inputs, m_notes); }))
            accept();
    }

    AppContext &m_ctx;
    Event m_event;
    QString m_notes;
    QVector<Row> m_rows;
    QLabel *m_total, *m_message;
};
}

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
    m_lines = new RowTableModel({QStringLiteral("Hotel"), QStringLiteral("Room and board"), QStringLiteral("Dates"),
                                 QStringLiteral("Rooms"), QStringLiteral("Client rate"), QStringLiteral("Markup"),
                                 QStringLiteral("Line total")},
                                this);
    m_lines->setRightAligned({3, 4, 5, 6});
    l->addWidget(Ui::table(m_lines, true));
    m_total = Ui::label(QString());
    m_total->setStyleSheet(QStringLiteral("font-size:17px;font-weight:600;"));
    l->addWidget(m_total, 0, Qt::AlignRight);
    m_message = Ui::label(QString());
    m_message->setVisible(false);
    l->addWidget(m_message);
    auto *row = new QHBoxLayout;
    m_editBtn = Ui::button(QStringLiteral("Edit hotels, rooms or dates"));
    row->addWidget(m_editBtn);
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
    connect(m_editBtn, &QPushButton::clicked, this, &ConfirmDealPage::editQuote);
}

void ConfirmDealPage::editQuote()
{
    if (m_quote.id == 0)
        return;
    // parent is the main window, not the page: page background rules would otherwise paint over the buttons
    EditDealDialog d(m_ctx, m_current, m_quote, window());
    if (d.exec() != QDialog::Accepted)
        return;
    Ui::guarded(this, [this] { loadEvent(); });
    Ui::setMessage(m_message, QStringLiteral("Saved. Check the hotels and dates below, then confirm the deal."), true);
    emit dataChanged();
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
        m_editBtn->setEnabled(false);
        return;
    }
    m_current = m_ctx.events->event(id);
    m_quote = m_ctx.quotes->currentQuotation(id);
    QVector<RowTableModel::Row> rows;
    bool sameDates = true;
    for (const auto &l : m_quote.lines) {
        const QDate in = l.checkIn.isValid() ? l.checkIn : m_current.checkIn;
        const QDate out = l.checkOut.isValid() ? l.checkOut : m_current.checkOut;
        sameDates &= in == m_current.checkIn && out == m_current.checkOut;
        RowTableModel::Row r;
        r.cells = {QStringLiteral("%1  %2").arg(l.hotel, Theme::stars(l.stars)), QStringLiteral("%1, %2").arg(l.roomType, l.board),
                   datesText(in, out), l.rooms, Theme::money(l.clientRate, 2), Theme::percent(l.markupPct),
                   Theme::money(Pricing::lineSell(l.clientRate, l.rooms, in.daysTo(out)))};
        if (in != m_current.checkIn || out != m_current.checkOut)
            r.colors.insert(2, Theme::Brass);
        rows << r;
    }
    m_lines->setRows(rows);
    const auto t = Pricing::totals(m_quote.lines, m_current.nights());
    if (m_quote.id == 0) {
        m_summary->setText(QStringLiteral("%1. No quotation saved yet: build it on the Quotations page first.").arg(m_current.clientName));
        m_total->clear();
        m_confirmBtn->setEnabled(false);
        m_editBtn->setEnabled(false);
        return;
    }
    m_summary->setText(QStringLiteral("%1. Quotation #%2, %3. %4, %5 rooms.")
                           .arg(m_current.clientName)
                           .arg(m_quote.id)
                           .arg(m_quote.status == QLatin1String("sent") ? QStringLiteral("sent ") + Theme::date(m_quote.sentAt.date())
                                                                        : QStringLiteral("saved ") + Theme::date(m_quote.createdAt.date()))
                           .arg(sameDates ? QStringLiteral("%1 nights").arg(m_current.nights())
                                          : QStringLiteral("dates differ by hotel"))
                           .arg(t.rooms));
    m_editBtn->setEnabled(true);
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
