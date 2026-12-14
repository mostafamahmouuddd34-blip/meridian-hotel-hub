#include "ui/pages/FinancePage.h"
#include "ui/Theme.h"
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QTabWidget>
#include <QTableView>

FinancePage::FinancePage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Finance"),
               QStringLiteral("Client invoices come from accepted quotations. GTBeds costs come from the bookings Operations records."),
               parent),
      m_ctx(ctx)
{
    m_tiles = new QHBoxLayout;
    m_tiles->setSpacing(14);
    body()->addLayout(m_tiles);
    m_alerts = new QVBoxLayout;
    m_alerts->setSpacing(8);
    body()->addLayout(m_alerts);

    auto *tabs = new QTabWidget;
    tabs->setDocumentMode(true);

    m_profit = new RowTableModel({QStringLiteral("Event"), QStringLiteral("Client"), QStringLiteral("Check-in"), QStringLiteral("Client total"),
                                  QStringLiteral("GTBeds cost"), QStringLiteral("Profit"), QStringLiteral("Margin"), QStringLiteral("Status")},
                                 this);
    m_profit->setRightAligned({3, 4, 5, 6});
    auto *profitTable = Ui::table(m_profit);
    profitTable->setMinimumHeight(300);
    tabs->addTab(profitTable, QStringLiteral("Profit by event"));

    m_receivables = new RowTableModel({QStringLiteral("Event"), QStringLiteral("Client"), QStringLiteral("Invoice"), QStringLiteral("Received"),
                                       QStringLiteral("Client owes"), QStringLiteral("Payment due")},
                                      this);
    m_receivables->setRightAligned({2, 3, 4});
    auto *recTable = Ui::table(m_receivables);
    recTable->setMinimumHeight(300);
    tabs->addTab(recTable, QStringLiteral("Clients owe us"));

    m_payables = new RowTableModel({QStringLiteral("Event"), QStringLiteral("GTBeds cost"), QStringLiteral("Paid to GTBeds"),
                                    QStringLiteral("We owe GTBeds"), QStringLiteral("Pay GTBeds by")},
                                   this);
    m_payables->setRightAligned({1, 2, 3});
    auto *payTable = Ui::table(m_payables);
    payTable->setMinimumHeight(300);
    tabs->addTab(payTable, QStringLiteral("We owe GTBeds"));

    m_payments = new RowTableModel({QStringLiteral("Date"), QStringLiteral("Direction"), QStringLiteral("Event"), QStringLiteral("Amount"),
                                    QStringLiteral("Method"), QStringLiteral("Reference")},
                                   this);
    m_payments->setRightAligned({3});
    auto *paymentsTable = Ui::table(m_payments);
    paymentsTable->setMinimumHeight(300);
    tabs->addTab(paymentsTable, QStringLiteral("Payments"));
    body()->addWidget(tabs);

    // Record a payment
    body()->addWidget(Ui::label(QStringLiteral("Record a payment"), QStringLiteral("sectionTitle")));
    auto *form = Ui::card();
    auto *g = new QGridLayout(form);
    g->setContentsMargins(22, 18, 22, 18);
    g->setHorizontalSpacing(16);
    g->setVerticalSpacing(12);
    m_direction = new QComboBox;
    m_direction->addItem(QStringLiteral("Received from client"), QStringLiteral("from_client"));
    m_direction->addItem(QStringLiteral("Paid to GTBeds"), QStringLiteral("to_gtbeds"));
    m_eventBox = new QComboBox;
    m_amount = new QDoubleSpinBox;
    m_amount->setRange(0, 100000000);
    m_amount->setDecimals(2);
    m_amount->setPrefix(QStringLiteral("€ "));
    m_paidOn = new QDateEdit(QDate::currentDate());
    m_paidOn->setCalendarPopup(true);
    m_paidOn->setDisplayFormat(QStringLiteral("d MMM yyyy"));
    m_method = new QLineEdit(QStringLiteral("Bank transfer"));
    m_reference = new QLineEdit;
    g->addWidget(Ui::field(QStringLiteral("Direction"), m_direction), 0, 0);
    g->addWidget(Ui::field(QStringLiteral("Event"), m_eventBox), 0, 1, 1, 2);
    g->addWidget(Ui::field(QStringLiteral("Amount"), m_amount), 0, 3);
    g->addWidget(Ui::field(QStringLiteral("Date"), m_paidOn), 1, 0);
    g->addWidget(Ui::field(QStringLiteral("Method"), m_method), 1, 1);
    g->addWidget(Ui::field(QStringLiteral("Reference"), m_reference), 1, 2);
    auto *save = Ui::button(QStringLiteral("Record payment"), QStringLiteral("primary"));
    g->addWidget(save, 1, 3, Qt::AlignBottom);
    m_message = Ui::label(QString());
    m_message->setVisible(false);
    g->addWidget(m_message, 2, 0, 1, 4);
    for (int c = 0; c < 4; ++c)
        g->setColumnStretch(c, 1);
    body()->addWidget(form);

    connect(save, &QPushButton::clicked, this, &FinancePage::recordPayment);
    connect(m_direction, &QComboBox::currentIndexChanged, this, &FinancePage::fillPaymentDefaults);
    connect(m_eventBox, &QComboBox::currentIndexChanged, this, &FinancePage::fillPaymentDefaults);
}

void FinancePage::refresh()
{
    const QDate today = QDate::currentDate();
    m_rows = m_ctx.finance->eventFinance();
    const FinanceTotals t = m_ctx.finance->totals(m_rows);

    Ui::clearLayout(m_tiles);
    m_tiles->addWidget(Ui::statTile(QStringLiteral("Clients owe us"), Theme::money(t.clientsOwe)));
    m_tiles->addWidget(Ui::statTile(QStringLiteral("We owe GTBeds"), Theme::money(t.owedToGtbeds), Theme::Brass));
    m_tiles->addWidget(Ui::statTile(QStringLiteral("Profit, all confirmed deals"), Theme::money(t.profit()),
                                    t.profit() < 0 ? Theme::RedText : Theme::Green));
    m_tiles->addWidget(Ui::statTile(QStringLiteral("Average margin"), Theme::percent(t.marginPct())));

    Ui::clearLayout(m_alerts);
    for (const auto &b : m_ctx.finance->costAlerts()) {
        auto *a = Ui::card(QStringLiteral("alertCard"));
        auto *al = new QVBoxLayout(a);
        al->setContentsMargins(16, 10, 16, 10);
        al->addWidget(Ui::label(QStringLiteral("Cost above quote: %1 at %2 was booked at %3 a night, quoted %4. Profit is %5 lower.")
                                    .arg(b.eventName, b.hotel, Theme::money(b.bookedNet, 2), Theme::money(b.quotedNet, 2),
                                         Theme::money((b.bookedNet - b.quotedNet) * b.rooms * b.nights()))));
        m_alerts->addWidget(a);
    }
    for (const auto &f : m_rows) {
        if (f.clientOwes() > 0.5 && f.clientDueDate.isValid() && f.clientDueDate < today) {
            auto *a = Ui::card(QStringLiteral("alertCard"));
            auto *al = new QVBoxLayout(a);
            al->setContentsMargins(16, 10, 16, 10);
            al->addWidget(Ui::label(QStringLiteral("Overdue: %1 owes %2 for %3 (due %4).")
                                        .arg(f.clientName, Theme::money(f.clientOwes()), f.eventName, Theme::date(f.clientDueDate))));
            m_alerts->addWidget(a);
        }
    }

    QVector<RowTableModel::Row> profit, rec, pay;
    for (const auto &f : m_rows) {
        RowTableModel::Row p;
        p.id = f.eventId;
        p.cells = {f.eventName, f.clientName, Theme::date(f.checkIn), Theme::money(f.revenue), Theme::money(f.cost),
                   Theme::money(f.profit()), Theme::percent(f.marginPct()), EventStatus::label(f.status)};
        p.colors.insert(4, Theme::Brass);
        p.colors.insert(5, f.profit() < 0 ? Theme::RedText : Theme::Green);
        profit << p;

        RowTableModel::Row r;
        r.id = f.eventId;
        r.cells = {f.eventName, f.clientName, Theme::money(f.revenue), Theme::money(f.receivedFromClient),
                   Theme::money(qMax(0.0, f.clientOwes())), Theme::date(f.clientDueDate)};
        if (f.clientOwes() > 0.5 && f.clientDueDate.isValid() && f.clientDueDate <= today)
            r.colors.insert(5, Theme::RedText);
        if (f.clientOwes() <= 0.5)
            r.colors.insert(4, Theme::Green);
        rec << r;

        RowTableModel::Row g;
        g.id = f.eventId;
        g.cells = {f.eventName, Theme::money(f.cost), Theme::money(f.paidToGtbeds), Theme::money(qMax(0.0, f.owedToGtbeds())),
                   Theme::date(f.gtbedsPayBy)};
        g.colors.insert(1, Theme::Brass);
        if (f.owedToGtbeds() > 0.5 && f.gtbedsPayBy.isValid() && f.gtbedsPayBy <= today)
            g.colors.insert(4, Theme::RedText);
        pay << g;
    }
    m_profit->setRows(profit);
    m_receivables->setRows(rec);
    m_payables->setRows(pay);

    QVector<RowTableModel::Row> pays;
    for (const auto &p : m_ctx.finance->payments()) {
        RowTableModel::Row r;
        r.id = p.id;
        const bool in = p.direction == QLatin1String("from_client");
        r.cells = {Theme::date(p.paidOn), in ? QStringLiteral("From client") : QStringLiteral("To GTBeds"), p.eventName,
                   (in ? QStringLiteral("+ ") : QStringLiteral("- ")) + Theme::money(p.amount, 2), p.method, p.reference};
        r.colors.insert(3, in ? Theme::Green : Theme::Brass);
        pays << r;
    }
    m_payments->setRows(pays);

    const int keep = m_eventBox->currentData().toInt();
    m_eventBox->blockSignals(true);
    m_eventBox->clear();
    for (const auto &f : m_rows)
        m_eventBox->addItem(QStringLiteral("%1 (%2)").arg(f.eventName, f.clientName), f.eventId);
    const int idx = m_eventBox->findData(keep);
    m_eventBox->setCurrentIndex(idx >= 0 ? idx : 0);
    m_eventBox->blockSignals(false);
    fillPaymentDefaults();
}

void FinancePage::fillPaymentDefaults()
{
    const int id = m_eventBox->currentData().toInt();
    for (const auto &f : m_rows) {
        if (f.eventId != id)
            continue;
        const bool in = m_direction->currentData().toString() == QLatin1String("from_client");
        m_amount->setValue(qMax(0.0, in ? f.clientOwes() : f.owedToGtbeds()));
    }
}

void FinancePage::recordPayment()
{
    Payment p;
    p.direction = m_direction->currentData().toString();
    p.eventId = m_eventBox->currentData().toInt();
    p.amount = m_amount->value();
    p.paidOn = m_paidOn->date();
    p.method = m_method->text().trimmed();
    p.reference = m_reference->text().trimmed();
    if (Ui::guarded(this, [&] { m_ctx.finance->recordPayment(p); })) {
        m_reference->clear();
        Ui::guarded(this, [this] { refresh(); });
        Ui::setMessage(m_message, QStringLiteral("Payment of %1 recorded.").arg(Theme::money(p.amount, 2)), true);
    }
}
