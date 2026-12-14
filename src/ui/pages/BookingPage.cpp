#include "ui/pages/BookingPage.h"
#include "ui/Theme.h"
#include <QCheckBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QTableView>

namespace {
QString statusLabel(const QString &s)
{
    if (s == QLatin1String("to_book")) return QStringLiteral("To book");
    if (s == QLatin1String("confirmed")) return QStringLiteral("Booked");
    if (s == QLatin1String("failed")) return QStringLiteral("Not available");
    if (s == QLatin1String("cancelled")) return QStringLiteral("Cancelled");
    return s;
}
QDateEdit *dateEdit()
{
    auto *e = new QDateEdit(QDate::currentDate());
    e->setCalendarPopup(true);
    e->setDisplayFormat(QStringLiteral("d MMM yyyy"));
    return e;
}
}

BookingPage::BookingPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Record GTBeds booking"),
               QStringLiteral("Book the confirmed hotels in GTBeds B2B, then record the references here."), parent),
      m_ctx(ctx)
{
    m_alerts = new QVBoxLayout;
    m_alerts->setSpacing(8);
    body()->addLayout(m_alerts);

    auto *head = new QHBoxLayout;
    head->addWidget(Ui::label(QStringLiteral("Hotels from confirmed deals"), QStringLiteral("sectionTitle")), 1);
    m_showAll = new QCheckBox(QStringLiteral("Show booked and closed too"));
    head->addWidget(m_showAll);
    body()->addLayout(head);

    m_model = new RowTableModel({QStringLiteral("Event"), QStringLiteral("Hotel"), QStringLiteral("Room"), QStringLiteral("Rooms"),
                                 QStringLiteral("Nights"), QStringLiteral("Quoted net"), QStringLiteral("Booked net"),
                                 QStringLiteral("Status"), QStringLiteral("GTBeds ref"), QStringLiteral("Pay GTBeds by")},
                                this);
    m_model->setRightAligned({3, 4, 5, 6});
    m_table = Ui::table(m_model);
    m_table->setMinimumHeight(240);
    body()->addWidget(m_table);

    // Form
    m_form = Ui::card(QStringLiteral("cardHighlight"));
    auto *g = new QGridLayout(m_form);
    g->setContentsMargins(22, 18, 22, 18);
    g->setHorizontalSpacing(16);
    g->setVerticalSpacing(12);
    m_formTitle = Ui::label(QString(), QStringLiteral("sectionTitle"));
    m_formInfo = Ui::label(QString(), QStringLiteral("muted"));
    g->addWidget(m_formTitle, 0, 0, 1, 4);
    g->addWidget(m_formInfo, 1, 0, 1, 4);
    m_ref = new QLineEdit;
    m_ref->setPlaceholderText(QStringLiteral("GTB-B-"));
    m_conf = new QLineEdit;
    m_net = new QDoubleSpinBox;
    m_net->setRange(0, 100000);
    m_net->setDecimals(2);
    m_net->setPrefix(QStringLiteral("€ "));
    m_rooms = new QSpinBox;
    m_rooms->setRange(1, 10000);
    m_freeCancel = dateEdit();
    m_payBy = dateEdit();
    m_guests = new QPlainTextEdit;
    m_guests->setPlaceholderText(QStringLiteral("One guest per line, or 'rooming list to follow'"));
    m_guests->setFixedHeight(80);
    g->addWidget(Ui::field(QStringLiteral("GTBeds booking reference"), m_ref), 2, 0);
    g->addWidget(Ui::field(QStringLiteral("Hotel confirmation number"), m_conf), 2, 1);
    g->addWidget(Ui::field(QStringLiteral("Net rate booked, per night"), m_net), 2, 2);
    g->addWidget(Ui::field(QStringLiteral("Rooms booked"), m_rooms), 2, 3);
    g->addWidget(Ui::field(QStringLiteral("Free cancellation until"), m_freeCancel), 3, 0);
    g->addWidget(Ui::field(QStringLiteral("Pay GTBeds by"), m_payBy), 3, 1);
    g->addWidget(Ui::field(QStringLiteral("Guest names"), m_guests), 3, 2, 2, 2);
    m_alert = Ui::label(QString(), QStringLiteral("errorText"));
    m_alert->setVisible(false);
    g->addWidget(m_alert, 5, 0, 1, 4);
    m_message = Ui::label(QString());
    m_message->setVisible(false);
    g->addWidget(m_message, 6, 0, 1, 4);
    auto *buttons = new QHBoxLayout;
    m_failBtn = Ui::button(QStringLiteral("Not available in GTBeds"));
    m_recordBtn = Ui::button(QStringLiteral("Record booking"), QStringLiteral("primary"));
    buttons->addStretch(1);
    buttons->addWidget(m_failBtn);
    buttons->addWidget(m_recordBtn);
    g->addLayout(buttons, 7, 0, 1, 4);
    for (int c = 0; c < 4; ++c)
        g->setColumnStretch(c, 1);
    body()->addWidget(m_form);

    connect(m_showAll, &QCheckBox::toggled, this, [this] { Ui::guarded(this, [this] { refresh(); }); });
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, [this] { showSelected(); });
    connect(m_net, &QDoubleSpinBox::valueChanged, this, &BookingPage::updateAlert);
    connect(m_recordBtn, &QPushButton::clicked, this, &BookingPage::record);
    connect(m_failBtn, &QPushButton::clicked, this, &BookingPage::notAvailable);
}

void BookingPage::refresh()
{
    m_bookings = m_ctx.bookings->bookings();
    m_visible.clear();
    QVector<RowTableModel::Row> rows;
    const QDate today = QDate::currentDate();
    for (const auto &b : m_bookings) {
        if (!m_showAll->isChecked() && b.status != QLatin1String("to_book") && b.status != QLatin1String("failed"))
            continue;
        m_visible << b;
        RowTableModel::Row r;
        r.id = b.id;
        r.cells = {b.eventName, b.hotel, b.roomType, b.rooms, b.nights(), Theme::money(b.quotedNet, 2),
                   b.bookedNet >= 0 ? Theme::money(b.bookedNet, 2) : QStringLiteral("—"), statusLabel(b.status),
                   b.gtbedsRef.isEmpty() ? QStringLiteral("—") : b.gtbedsRef, Theme::date(b.gtbedsPayBy)};
        r.colors.insert(5, Theme::Brass);
        r.colors.insert(6, b.costAboveQuote() ? Theme::RedText : Theme::Brass);
        r.colors.insert(7, b.status == QLatin1String("to_book") ? Theme::Coral
                           : b.status == QLatin1String("confirmed") ? Theme::Green : Theme::RedText);
        if (b.gtbedsPayBy.isValid() && b.gtbedsPayBy < today)
            r.colors.insert(9, Theme::RedText);
        rows << r;
    }
    m_model->setRows(rows);
    m_table->resizeColumnsToContents();

    // Cost-above-quote alerts
    Ui::clearLayout(m_alerts);
    for (const auto &b : m_bookings) {
        if (b.status != QLatin1String("confirmed") || !b.costAboveQuote())
            continue;
        auto *a = Ui::card(QStringLiteral("alertCard"));
        auto *al = new QVBoxLayout(a);
        al->setContentsMargins(16, 10, 16, 10);
        al->addWidget(Ui::label(QStringLiteral("Cost above quote: %1, %2. Booked at %3 a night, quoted %4 (%5 more over the stay).")
                                    .arg(b.hotel, b.eventName, Theme::money(b.bookedNet, 2), Theme::money(b.quotedNet, 2),
                                         Theme::money((b.bookedNet - b.quotedNet) * b.rooms * b.nights(), 0))));
        m_alerts->addWidget(a);
    }

    int select = 0;
    for (int i = 0; i < m_visible.size(); ++i)
        if (m_focusEvent && m_visible.at(i).eventId == m_focusEvent) {
            select = i;
            break;
        }
    m_focusEvent = 0;
    if (!m_visible.isEmpty())
        m_table->selectRow(select);
    showSelected();
}

void BookingPage::focusEvent(int eventId)
{
    m_focusEvent = eventId;
    Ui::guarded(this, [this] { refresh(); });
}

Booking BookingPage::selected() const
{
    const int row = m_table->currentIndex().row();
    return row >= 0 && row < m_visible.size() ? m_visible.at(row) : Booking{};
}

void BookingPage::showSelected()
{
    const Booking b = selected();
    m_message->setVisible(false);
    m_form->setVisible(b.id > 0);
    if (b.id == 0)
        return;
    const bool editable = b.status == QLatin1String("to_book") || b.status == QLatin1String("confirmed");
    m_formTitle->setText(QStringLiteral("%1 for %2").arg(b.hotel, b.eventName));
    m_formInfo->setText(QStringLiteral("%1. %2 rooms, %3, %4 to %5 (%6 nights). Quoted net %7 a night.%8")
                            .arg(b.clientName)
                            .arg(b.rooms)
                            .arg(b.roomType, Theme::shortDate(b.checkIn), Theme::date(b.checkOut))
                            .arg(b.nights())
                            .arg(Theme::money(b.quotedNet, 2),
                                 b.status == QLatin1String("failed") ? QStringLiteral(" Marked not available: ") + b.note : QString()));
    m_ref->setText(b.gtbedsRef);
    m_conf->setText(b.hotelConfirmation);
    m_net->setValue(b.bookedNet >= 0 ? b.bookedNet : b.quotedNet);
    m_rooms->setValue(b.rooms);
    m_freeCancel->setDate(b.freeCancelUntil.isValid() ? b.freeCancelUntil : b.checkIn.addDays(-14));
    m_payBy->setDate(b.gtbedsPayBy.isValid() ? b.gtbedsPayBy : qMax(QDate::currentDate(), b.checkIn.addDays(-21)));
    m_guests->setPlainText(b.guestNames);
    for (QWidget *w : {static_cast<QWidget *>(m_ref), static_cast<QWidget *>(m_conf), static_cast<QWidget *>(m_net),
                       static_cast<QWidget *>(m_rooms), static_cast<QWidget *>(m_freeCancel), static_cast<QWidget *>(m_payBy),
                       static_cast<QWidget *>(m_guests), static_cast<QWidget *>(m_recordBtn)})
        w->setEnabled(editable);
    m_failBtn->setEnabled(b.status == QLatin1String("to_book"));
    m_recordBtn->setText(b.status == QLatin1String("confirmed") ? QStringLiteral("Update booking") : QStringLiteral("Record booking"));
    updateAlert();
}

void BookingPage::updateAlert()
{
    const Booking b = selected();
    if (b.id == 0) {
        m_alert->setVisible(false);
        return;
    }
    const double diff = m_net->value() - b.quotedNet;
    if (diff > 0.004) {
        m_alert->setText(QStringLiteral("Alert: %1 a night above the quoted net (%2 over the stay). The Manager will see this.")
                             .arg(Theme::money(diff, 2), Theme::money(diff * m_rooms->value() * b.nights(), 0)));
        m_alert->setVisible(true);
    } else {
        m_alert->setVisible(false);
    }
}

void BookingPage::record()
{
    const Booking b = selected();
    if (b.id == 0)
        return;
    BookingRecord r;
    r.bookingId = b.id;
    r.gtbedsRef = m_ref->text().trimmed();
    r.hotelConfirmation = m_conf->text().trimmed();
    r.bookedNet = m_net->value();
    r.rooms = m_rooms->value();
    r.freeCancelUntil = m_freeCancel->date();
    r.gtbedsPayBy = m_payBy->date();
    r.guestNames = m_guests->toPlainText().trimmed();
    bool above = false;
    if (!Ui::guarded(this, [&] { above = m_ctx.bookings->recordBooking(r); }))
        return;
    Ui::guarded(this, [this] { refresh(); });
    if (above)
        Ui::showInfo(this, QStringLiteral("Cost above quote"), QStringLiteral("Booking recorded, but the net rate is above what Sales quoted. "
                                           "The Manager has been alerted on the Finance page."));
    emit dataChanged();
}

void BookingPage::notAvailable()
{
    const Booking b = selected();
    if (b.id == 0)
        return;
    bool ok = false;
    const QString note = QInputDialog::getText(this, QStringLiteral("Not available in GTBeds"),
                                               QStringLiteral("What did GTBeds show? Sales will offer the client an alternative."),
                                               QLineEdit::Normal, QStringLiteral("Sold out for these dates"), &ok);
    if (!ok)
        return;
    if (Ui::guarded(this, [&] { m_ctx.bookings->markUnavailable(b.id, note); })) {
        Ui::guarded(this, [this] { refresh(); });
        emit dataChanged();
    }
}
