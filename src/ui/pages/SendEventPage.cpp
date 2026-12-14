#include "ui/pages/SendEventPage.h"
#include "ui/Theme.h"
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QTableView>

namespace {
QDateEdit *dateEdit(const QDate &d)
{
    auto *e = new QDateEdit(d);
    e->setCalendarPopup(true);
    e->setDisplayFormat(QStringLiteral("d MMM yyyy"));
    return e;
}
}

SendEventPage::SendEventPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Send event to Operations"),
               QStringLiteral("Only the Manager can do this. Operations gets it in their to-do list straight away."), parent),
      m_ctx(ctx)
{
    auto *form = Ui::card();
    auto *g = new QGridLayout(form);
    g->setContentsMargins(24, 22, 24, 22);
    g->setHorizontalSpacing(16);
    g->setVerticalSpacing(14);

    m_client = new QComboBox;
    m_client->setEditable(true);
    m_client->setInsertPolicy(QComboBox::NoInsert);
    m_name = new QLineEdit;
    m_name->setPlaceholderText(QStringLiteral("e.g. Digital Health Berlin"));
    m_city = new QLineEdit;
    m_venue = new QLineEdit;
    m_checkIn = dateEdit(QDate::currentDate().addDays(90));
    m_checkOut = dateEdit(QDate::currentDate().addDays(93));
    m_rooms = new QSpinBox;
    m_rooms->setRange(1, 5000);
    m_rooms->setValue(25);
    m_roomType = new QComboBox;
    m_roomType->setEditable(true);
    m_roomType->addItems({QStringLiteral("Single"), QStringLiteral("Double"), QStringLiteral("Twin"), QStringLiteral("Suite"), QStringLiteral("Mixed")});
    m_stars = new QComboBox;
    m_stars->addItems({QStringLiteral("5"), QStringLiteral("4"), QStringLiteral("3"), QStringLiteral("2")});
    m_stars->setCurrentIndex(1);
    m_budget = new QDoubleSpinBox;
    m_budget->setRange(0, 100000);
    m_budget->setPrefix(QStringLiteral("€ "));
    m_budget->setValue(150);
    m_km = new QDoubleSpinBox;
    m_km->setRange(0, 200);
    m_km->setSuffix(QStringLiteral(" km"));
    m_km->setValue(3);
    m_due = dateEdit(QDate::currentDate().addDays(4));
    m_ops = new QComboBox;
    m_sales = new QComboBox;
    m_notes = new QPlainTextEdit;
    m_notes->setPlaceholderText(QStringLiteral("Anything Operations should know"));
    m_notes->setFixedHeight(70);

    g->addWidget(Ui::field(QStringLiteral("Client"), m_client), 0, 0, 1, 2);
    g->addWidget(Ui::field(QStringLiteral("Event name"), m_name), 0, 2, 1, 2);
    g->addWidget(Ui::field(QStringLiteral("City"), m_city), 1, 0);
    g->addWidget(Ui::field(QStringLiteral("Venue"), m_venue), 1, 1, 1, 3);
    g->addWidget(Ui::field(QStringLiteral("Check-in"), m_checkIn), 2, 0);
    g->addWidget(Ui::field(QStringLiteral("Check-out"), m_checkOut), 2, 1);
    g->addWidget(Ui::field(QStringLiteral("Rooms needed"), m_rooms), 2, 2);
    g->addWidget(Ui::field(QStringLiteral("Room type"), m_roomType), 2, 3);
    g->addWidget(Ui::field(QStringLiteral("Star rating"), m_stars), 3, 0);
    g->addWidget(Ui::field(QStringLiteral("Budget per night"), m_budget), 3, 1);
    g->addWidget(Ui::field(QStringLiteral("Max distance to venue"), m_km), 3, 2);
    g->addWidget(Ui::field(QStringLiteral("Options needed by"), m_due), 3, 3);
    g->addWidget(Ui::field(QStringLiteral("Operations person (optional)"), m_ops), 4, 0, 1, 2);
    g->addWidget(Ui::field(QStringLiteral("Sales person (optional)"), m_sales), 4, 2, 1, 2);
    g->addWidget(Ui::field(QStringLiteral("Notes"), m_notes), 5, 0, 1, 4);
    for (int c = 0; c < 4; ++c)
        g->setColumnStretch(c, 1);

    auto *row = new QHBoxLayout;
    m_result = Ui::label(QString());
    m_result->setVisible(false);
    row->addWidget(m_result, 1);
    auto *send = Ui::button(QStringLiteral("Send to Operations"), QStringLiteral("primary"));
    connect(send, &QPushButton::clicked, this, &SendEventPage::send);
    row->addWidget(send);
    g->addLayout(row, 6, 0, 1, 4);
    body()->addWidget(form);

    // Events already sent
    body()->addWidget(Ui::label(QStringLiteral("Events sent"), QStringLiteral("sectionTitle")));
    m_model = new RowTableModel({QStringLiteral("Event"), QStringLiteral("Client"), QStringLiteral("City"),
                                 QStringLiteral("Dates"), QStringLiteral("Rooms"), QStringLiteral("Options due"),
                                 QStringLiteral("Status")},
                                this);
    m_model->setRightAligned({4});
    m_table = new QTableView;
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setShowGrid(false);
    m_table->setMinimumHeight(260);
    body()->addWidget(m_table);
    auto *cancel = Ui::button(QStringLiteral("Cancel selected event"));
    connect(cancel, &QPushButton::clicked, this, &SendEventPage::cancelSelected);
    body()->addWidget(cancel, 0, Qt::AlignLeft);
}

void SendEventPage::refresh()
{
    const QString client = m_client->currentText();
    m_client->clear();
    m_client->addItems(m_ctx.events->clientNames());
    m_client->setEditText(client);

    auto fill = [this](QComboBox *box, Team team, const QString &any) {
        const int keep = box->currentData().toInt();
        box->clear();
        box->addItem(any, 0);
        for (const auto &s : m_ctx.events->staffInTeam(team))
            box->addItem(s.fullName, s.id);
        box->setCurrentIndex(qMax(0, box->findData(keep)));
    };
    fill(m_ops, Team::Operations, QStringLiteral("Anyone in Operations"));
    fill(m_sales, Team::Sales, QStringLiteral("Anyone in Sales"));

    QVector<RowTableModel::Row> rows;
    const QDate today = QDate::currentDate();
    for (const auto &e : m_ctx.events->events()) {
        RowTableModel::Row r;
        r.id = e.id;
        r.cells = {e.name, e.clientName, e.city,
                   QStringLiteral("%1 to %2").arg(Theme::shortDate(e.checkIn), Theme::date(e.checkOut)), e.rooms,
                   Theme::date(e.optionsDue), EventStatus::label(e.status)};
        if (e.status == EventStatus::Sent && e.optionsDue < today)
            r.colors.insert(5, Theme::RedText);
        if (e.status == EventStatus::Cancelled)
            r.colors.insert(6, Theme::Muted);
        rows << r;
    }
    m_model->setRows(rows);
    m_table->resizeColumnsToContents();
}

void SendEventPage::send()
{
    EventDraft d;
    d.client = m_client->currentText().trimmed();
    d.name = m_name->text().trimmed();
    d.city = m_city->text().trimmed();
    d.venue = m_venue->text().trimmed();
    d.checkIn = m_checkIn->date();
    d.checkOut = m_checkOut->date();
    d.rooms = m_rooms->value();
    d.roomType = m_roomType->currentText().trimmed();
    d.stars = m_stars->currentText().toInt();
    d.budgetPerNight = m_budget->value();
    d.maxDistanceKm = m_km->value();
    d.optionsDue = m_due->date();
    d.notes = m_notes->toPlainText().trimmed();
    d.opsAssignee = m_ops->currentData().toInt();
    d.salesAssignee = m_sales->currentData().toInt();

    const QStringList problems = d.validate();
    if (!problems.isEmpty()) {
        Ui::setMessage(m_result, problems.join(QLatin1Char(' ')), false);
        return;
    }
    if (Ui::guarded(this, [&] { m_ctx.events->sendEvent(d); })) {
        Ui::setMessage(m_result, QStringLiteral("Sent. %1 is now in the Operations to-do list.").arg(d.name), true);
        m_name->clear();
        m_venue->clear();
        m_notes->clear();
        Ui::guarded(this, [this] { refresh(); });
    }
}

void SendEventPage::cancelSelected()
{
    const auto sel = m_table->selectionModel()->selectedRows();
    if (sel.isEmpty()) {
        Ui::showError(this, QStringLiteral("Select an event in the table first."));
        return;
    }
    const int id = m_model->idAt(sel.first().row());
    bool ok = false;
    const QString reason = QInputDialog::getText(this, QStringLiteral("Cancel event"),
                                                 QStringLiteral("Why is this event cancelled? Hotels not yet booked will be cancelled too."),
                                                 QLineEdit::Normal, QString(), &ok);
    if (!ok)
        return;
    if (Ui::guarded(this, [&] { m_ctx.events->cancelEvent(id, reason); }))
        Ui::guarded(this, [this] { refresh(); });
}
