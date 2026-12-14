#include "ui/pages/QuotationPage.h"
#include "ui/Theme.h"
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QPageLayout>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QTableView>
#include <QTextBrowser>
#include <QTextDocument>

namespace {
QLabel *totalValue()
{
    auto *l = Ui::label(QStringLiteral("—"), QStringLiteral("bigNumber"));
    return l;
}
QWidget *totalTile(const QString &caption, QLabel *value)
{
    auto *f = Ui::card();
    auto *l = new QVBoxLayout(f);
    l->setContentsMargins(16, 12, 16, 12);
    l->addWidget(Ui::label(caption, QStringLiteral("bigNumberLabel")));
    l->addWidget(value);
    return f;
}
}

QuotationPage::QuotationPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Quotation builder"),
               QStringLiteral("Pick hotels from what Operations submitted, set rooms and markup, then send the proposal to the client."),
               parent),
      m_ctx(ctx)
{
    auto *top = Ui::card();
    auto *tl = new QVBoxLayout(top);
    tl->setContentsMargins(22, 18, 22, 18);
    tl->setSpacing(8);
    auto *pick = new QHBoxLayout;
    m_event = new QComboBox;
    m_event->setMinimumWidth(420);
    pick->addWidget(Ui::field(QStringLiteral("Event"), m_event), 1);
    m_status = Ui::chip(QString(), QStringLiteral("info"));
    pick->addWidget(m_status, 0, Qt::AlignBottom);
    tl->addLayout(pick);
    m_summary = Ui::label(QString(), QStringLiteral("muted"));
    tl->addWidget(m_summary);
    body()->addWidget(top);

    auto *head = new QHBoxLayout;
    head->addWidget(Ui::label(QStringLiteral("Hotels in this quotation"), QStringLiteral("sectionTitle")), 1);
    head->addWidget(Ui::fieldLabel(QStringLiteral("Set every markup to")));
    m_allMarkup = new QDoubleSpinBox;
    m_allMarkup->setRange(0, 500);
    m_allMarkup->setSuffix(QStringLiteral(" %"));
    m_allMarkup->setValue(15);
    head->addWidget(m_allMarkup);
    auto *apply = Ui::button(QStringLiteral("Apply"));
    head->addWidget(apply);
    body()->addLayout(head);
    body()->addWidget(Ui::label(QStringLiteral("Tick Include, then double-click Rooms or Markup to change them."), QStringLiteral("brassNote")));

    m_model = new QuoteLinesModel(this);
    m_table = Ui::table(m_model, true);
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);
    body()->addWidget(m_table);

    m_roomsCheck = Ui::label(QString());
    body()->addWidget(m_roomsCheck);

    auto *totals = new QHBoxLayout;
    totals->setSpacing(14);
    m_tRooms = totalValue();
    m_tSell = totalValue();
    m_tCost = totalValue();
    m_tProfit = totalValue();
    m_tMargin = totalValue();
    totals->addWidget(totalTile(QStringLiteral("Rooms"), m_tRooms));
    totals->addWidget(totalTile(QStringLiteral("Client total"), m_tSell));
    totals->addWidget(totalTile(QStringLiteral("Net cost (GTBeds)"), m_tCost));
    totals->addWidget(totalTile(QStringLiteral("Profit"), m_tProfit));
    totals->addWidget(totalTile(QStringLiteral("Margin"), m_tMargin));
    body()->addLayout(totals);

    m_notes = new QPlainTextEdit;
    m_notes->setPlaceholderText(QStringLiteral("Notes for the client, shown on the proposal (payment terms, deadlines...)"));
    m_notes->setFixedHeight(70);
    body()->addWidget(Ui::field(QStringLiteral("Proposal notes"), m_notes));

    m_message = Ui::label(QString());
    m_message->setVisible(false);
    body()->addWidget(m_message);

    auto *actions = new QHBoxLayout;
    actions->addStretch(1);
    m_saveBtn = Ui::button(QStringLiteral("Save quotation"));
    m_sentBtn = Ui::button(QStringLiteral("Mark as sent to client"), QStringLiteral("primary"));
    actions->addWidget(m_saveBtn);
    actions->addWidget(m_sentBtn);
    body()->addLayout(actions);

    // Client-facing proposal
    auto *propHead = new QHBoxLayout;
    propHead->addWidget(Ui::label(QStringLiteral("Client-facing proposal"), QStringLiteral("sectionTitle")), 1);
    auto *copy = Ui::button(QStringLiteral("Copy text"), QStringLiteral("link"));
    auto *pdf = Ui::button(QStringLiteral("Save as PDF..."));
    propHead->addWidget(copy);
    propHead->addWidget(pdf);
    body()->addLayout(propHead);
    body()->addWidget(Ui::label(QStringLiteral("What the client sees: hotels and client rates only. No net rates, no markup."), QStringLiteral("muted")));
    m_proposal = new QTextBrowser;
    m_proposal->setMinimumHeight(380);
    m_proposal->setStyleSheet(QStringLiteral("QTextBrowser{background:#FFFFFF;border:0;border-radius:14px;padding:16px;}"));
    body()->addWidget(m_proposal);

    connect(m_event, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_loading)
            Ui::guarded(this, [this] { loadEvent(); });
    });
    connect(apply, &QPushButton::clicked, this, [this] { m_model->setAllMarkups(m_allMarkup->value()); });
    connect(m_model, &QuoteLinesModel::totalsChanged, this, &QuotationPage::updateTotals);
    connect(m_notes, &QPlainTextEdit::textChanged, this, [this] { m_proposal->setHtml(proposalHtml()); });
    connect(m_saveBtn, &QPushButton::clicked, this, [this] { save(); });
    connect(m_sentBtn, &QPushButton::clicked, this, &QuotationPage::markSent);
    connect(copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_proposal->toPlainText());
        Ui::setMessage(m_message, QStringLiteral("Proposal copied. Paste it into your email."), true);
    });
    connect(pdf, &QPushButton::clicked, this, &QuotationPage::exportPdf);
}

void QuotationPage::refresh()
{
    const int keep = m_event->currentData().toInt();
    m_loading = true;
    m_event->clear();
    for (const auto &e : m_ctx.quotes->eventsWithOptions())
        if (e.status == EventStatus::OptionsSubmitted || e.status == EventStatus::Quoted)
            m_event->addItem(QStringLiteral("%1  (%2)").arg(e.name, e.clientName), e.id);
    m_loading = false;
    const int idx = m_event->findData(keep);
    m_event->setCurrentIndex(idx >= 0 ? idx : 0);
    loadEvent();
}

void QuotationPage::focusEvent(int eventId)
{
    const int idx = m_event->findData(eventId);
    if (idx >= 0)
        m_event->setCurrentIndex(idx);
}

void QuotationPage::loadEvent()
{
    m_message->setVisible(false);
    const int id = m_event->currentData().toInt();
    m_current = Event{};
    m_quote = Quotation{};
    if (id == 0) {
        m_summary->setText(QStringLiteral("No events to quote. Events appear here once Operations submits hotel options."));
        m_status->setVisible(false);
        m_model->setOptions({}, 1, 0);
        m_saveBtn->setEnabled(false);
        m_sentBtn->setEnabled(false);
        m_proposal->clear();
        return;
    }
    m_current = m_ctx.events->event(id);
    m_quote = m_ctx.quotes->currentQuotation(id);
    m_summary->setText(QStringLiteral("%1. %2. %3 nights.").arg(m_current.clientName, m_current.summaryLine()).arg(m_current.nights()));
    m_model->setOptions(m_ctx.quotes->submittedOptions(id), m_current.nights(), m_current.rooms);
    m_model->applyQuotation(m_quote);
    m_notes->setPlainText(m_quote.notes);
    m_status->setVisible(true);
    if (m_quote.id == 0)
        m_status->setText(QStringLiteral("No quotation yet"));
    else if (m_quote.status == QLatin1String("sent"))
        m_status->setText(QStringLiteral("Quotation #%1 sent %2").arg(m_quote.id).arg(Theme::shortDate(m_quote.sentAt.date())));
    else
        m_status->setText(QStringLiteral("Quotation #%1 draft").arg(m_quote.id));
    m_saveBtn->setEnabled(true);
    m_table->resizeColumnsToContents();
    updateTotals();
}

void QuotationPage::updateTotals()
{
    const auto lines = m_model->lines();
    const auto t = Pricing::totals(lines, m_model->nights());
    m_tRooms->setText(QString::number(t.rooms));
    m_tSell->setText(Theme::money(t.sell));
    m_tCost->setText(Theme::money(t.cost));
    m_tProfit->setText(Theme::money(t.profit()));
    m_tProfit->setStyleSheet(t.profit() < 0 ? QStringLiteral("color:#B3261E;") : QStringLiteral("color:#0F7B55;"));
    m_tMargin->setText(Theme::percent(t.marginPct()));
    if (m_current.id) {
        if (t.rooms == m_current.rooms)
            Ui::setMessage(m_roomsCheck, QStringLiteral("Rooms match the %1 the client needs.").arg(m_current.rooms), true);
        else
            Ui::setMessage(m_roomsCheck, QStringLiteral("The client needs %1 rooms; this quotation has %2.").arg(m_current.rooms).arg(t.rooms), false);
        double overBudget = 0;
        for (const auto &l : lines)
            if (l.clientRate > m_current.budgetPerNight && m_current.budgetPerNight > 0)
                overBudget = qMax(overBudget, l.clientRate);
        if (overBudget > 0)
            m_roomsCheck->setText(m_roomsCheck->text() + QStringLiteral("  Some client rates are above the budget of %1 a night.")
                                                             .arg(Theme::money(m_current.budgetPerNight)));
    } else {
        m_roomsCheck->setVisible(false);
    }
    m_sentBtn->setEnabled(m_current.id && !lines.isEmpty());
    m_proposal->setHtml(proposalHtml());
}

QString QuotationPage::proposalHtml() const
{
    if (!m_current.id)
        return {};
    const auto lines = m_model->lines();
    const auto t = Pricing::totals(lines, m_model->nights());
    QString rows;
    for (const auto &l : lines) {
        rows += QStringLiteral("<tr><td style='padding:8px;border-bottom:1px solid #D9E0E8'><b>%1</b><br><span style='color:#4A5A6E'>%2, %3</span></td>"
                               "<td style='padding:8px;border-bottom:1px solid #D9E0E8' align='right'>%4</td>"
                               "<td style='padding:8px;border-bottom:1px solid #D9E0E8' align='right'>%5</td>"
                               "<td style='padding:8px;border-bottom:1px solid #D9E0E8' align='right'>%6</td></tr>")
                    .arg(l.hotel.toHtmlEscaped() + QStringLiteral(" ") + Theme::stars(l.stars), l.roomType.toHtmlEscaped(), l.board)
                    .arg(l.rooms)
                    .arg(Theme::money(l.clientRate, 2), Theme::money(Pricing::lineSell(l.clientRate, l.rooms, m_model->nights())));
    }
    const QString notes = m_notes->toPlainText().trimmed().toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return QStringLiteral(
               "<div style='font-family:\"%10\";color:#0F2236'>"
               "<p style='color:#9C6F12;font-weight:600'>MERIDIAN EVENT STAYS</p>"
               "<h2 style='margin:0'>Hotel proposal: %1</h2>"
               "<p style='color:#4A5A6E'>Prepared for %2 on %3.<br>%4, %5 to %6 (%7 nights).</p>"
               "<table width='100%' cellspacing='0' style='margin-top:8px'>"
               "<tr><th align='left' style='padding:8px;color:#4A5A6E'>Hotel</th><th align='right' style='padding:8px;color:#4A5A6E'>Rooms</th>"
               "<th align='right' style='padding:8px;color:#4A5A6E'>Rate per room, per night</th><th align='right' style='padding:8px;color:#4A5A6E'>Total</th></tr>"
               "%8"
               "<tr><td colspan='3' align='right' style='padding:10px 8px'><b>Total for the stay</b></td>"
               "<td align='right' style='padding:10px 8px'><b>%9</b></td></tr></table>")
               .arg(m_current.name.toHtmlEscaped(), m_current.clientName.toHtmlEscaped(), Theme::date(QDate::currentDate()),
                    (m_current.venue.isEmpty() ? m_current.city : m_current.venue + QStringLiteral(", ") + m_current.city).toHtmlEscaped(),
                    Theme::shortDate(m_current.checkIn), Theme::date(m_current.checkOut))
               .arg(m_current.nights())
               .arg(rows.isEmpty() ? QStringLiteral("<tr><td colspan='4' style='padding:8px;color:#4A5A6E'>Include at least one hotel.</td></tr>") : rows,
                    Theme::money(t.sell, 2), QApplication::font().family())
           + (notes.isEmpty() ? QString() : QStringLiteral("<p>%1</p>").arg(notes))
           + QStringLiteral("<p style='color:#4A5A6E'>Rates are per room per night and include taxes unless stated. "
                            "Availability is held subject to confirmation.</p></div>");
}

int QuotationPage::save()
{
    if (!m_current.id)
        return 0;
    int id = 0;
    if (!Ui::guarded(this, [&] { id = m_ctx.quotes->saveQuotation(m_current.id, m_model->inputs(), m_notes->toPlainText().trimmed()); }))
        return 0;
    Ui::guarded(this, [this] { loadEvent(); });
    Ui::setMessage(m_message, QStringLiteral("Quotation #%1 saved.").arg(id), true);
    return id;
}

void QuotationPage::markSent()
{
    if (!m_current.id)
        return;
    if (!Ui::confirm(this, QStringLiteral("Mark as sent"),
                     QStringLiteral("Save this quotation and mark it as sent to %1? Send the proposal by email or PDF yourself.")
                         .arg(m_current.clientName),
                     QStringLiteral("Mark as sent")))
        return;
    const int id = save();
    if (!id)
        return;
    if (Ui::guarded(this, [&] { m_ctx.quotes->markSent(id); })) {
        Ui::guarded(this, [this] { refresh(); });
        Ui::setMessage(m_message, QStringLiteral("Marked as sent. When the client accepts, confirm the deal on the Confirm deals page."), true);
        emit dataChanged();
    }
}

void QuotationPage::exportPdf()
{
    if (!m_current.id)
        return;
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save proposal as PDF"),
                                                      QStringLiteral("Proposal - %1.pdf").arg(m_current.name),
                                                      QStringLiteral("PDF (*.pdf)"));
    if (path.isEmpty())
        return;
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageMargins(QMarginsF(18, 18, 18, 18), QPageLayout::Millimeter);
    QTextDocument doc;
    doc.setHtml(proposalHtml());
    doc.print(&printer);
    Ui::setMessage(m_message, QStringLiteral("Saved %1.").arg(path), true);
}
