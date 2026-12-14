#include "ui/pages/AddOptionsPage.h"
#include "ui/Theme.h"
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QSpinBox>
#include <QTableView>

namespace {
enum Col { CHotel, CStars, CDistance, CRoom, CBoard, CNet, CRooms, CValid, CRef, CState };

QString boardName(const QString &code)
{
    if (code == QLatin1String("RO")) return QStringLiteral("Room only");
    if (code == QLatin1String("BB")) return QStringLiteral("Bed and breakfast");
    if (code == QLatin1String("HB")) return QStringLiteral("Half board");
    if (code == QLatin1String("FB")) return QStringLiteral("Full board");
    return code;
}
}

AddOptionsPage::AddOptionsPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Add hotel options from GTBeds"),
               QStringLiteral("Search GTBeds B2B, then type each hotel you find. Net rates are what GTBeds charges us."), parent),
      m_ctx(ctx)
{
    // ---- event
    auto *top = Ui::card();
    auto *tl = new QVBoxLayout(top);
    tl->setContentsMargins(22, 18, 22, 18);
    tl->setSpacing(10);
    m_event = new QComboBox;
    m_event->setMinimumWidth(420);
    tl->addWidget(Ui::field(QStringLiteral("Event"), m_event));
    m_summary = Ui::label(QString(), QStringLiteral("muted"));
    m_summary->setWordWrap(true);
    tl->addWidget(m_summary);
    body()->addWidget(top);

    // ---- hotel details form
    auto *form = Ui::card(QStringLiteral("cardHighlight"));
    auto *fl = new QVBoxLayout(form);
    fl->setContentsMargins(24, 20, 24, 20);
    fl->setSpacing(14);
    m_formTitle = Ui::label(QStringLiteral("Add a hotel"), QStringLiteral("sectionTitle"));
    fl->addWidget(m_formTitle);

    m_hotel = new QLineEdit;
    m_hotel->setPlaceholderText(QStringLiteral("Hotel name as shown in GTBeds"));
    m_stars = new QComboBox;
    for (int s = 5; s >= 1; --s)
        m_stars->addItem(QStringLiteral("%1  %2").arg(s).arg(QString(s, QChar(0x2605))), s);
    m_distance = new QDoubleSpinBox;
    m_distance->setRange(0, 500);
    m_distance->setDecimals(1);
    m_distance->setSingleStep(0.1);
    m_distance->setSuffix(QStringLiteral(" km"));
    m_roomType = new QLineEdit;
    m_roomType->setPlaceholderText(QStringLiteral("e.g. Superior Single"));
    m_board = new QComboBox;
    for (const char *code : {"RO", "BB", "HB", "FB"})
        m_board->addItem(QStringLiteral("%1 - %2").arg(QLatin1String(code), boardName(QLatin1String(code))), QLatin1String(code));
    m_net = new QDoubleSpinBox;
    m_net->setRange(0, 100000);
    m_net->setDecimals(2);
    m_net->setPrefix(QStringLiteral("€ "));
    m_rooms = new QSpinBox;
    m_rooms->setRange(0, 10000);
    m_validUntil = new QDateEdit;
    m_validUntil->setCalendarPopup(true);
    m_validUntil->setDisplayFormat(QStringLiteral("d MMM yyyy"));
    m_ref = new QLineEdit;
    m_ref->setPlaceholderText(QStringLiteral("e.g. GTB-Q-123456"));
    m_cancellation = new QLineEdit;
    m_cancellation->setPlaceholderText(QStringLiteral("e.g. Free cancellation until 30 days before arrival"));

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(12);
    grid->addWidget(Ui::field(QStringLiteral("Hotel name"), m_hotel), 0, 0, 1, 2);
    grid->addWidget(Ui::field(QStringLiteral("Stars"), m_stars), 0, 2);
    grid->addWidget(Ui::field(QStringLiteral("Distance to venue"), m_distance), 0, 3);
    grid->addWidget(Ui::field(QStringLiteral("Room type"), m_roomType), 1, 0);
    grid->addWidget(Ui::field(QStringLiteral("Board"), m_board), 1, 1);
    grid->addWidget(Ui::field(QStringLiteral("Net rate per night (GTBeds)"), m_net), 1, 2);
    grid->addWidget(Ui::field(QStringLiteral("Rooms available"), m_rooms), 1, 3);
    grid->addWidget(Ui::field(QStringLiteral("Rate valid until"), m_validUntil), 2, 0);
    grid->addWidget(Ui::field(QStringLiteral("GTBeds reference"), m_ref), 2, 1);
    grid->addWidget(Ui::field(QStringLiteral("Cancellation policy"), m_cancellation), 2, 2, 1, 2);
    for (int c = 0; c < 4; ++c)
        grid->setColumnStretch(c, 1);
    fl->addLayout(grid);

    m_formMessage = Ui::label(QString());
    m_formMessage->setVisible(false);
    fl->addWidget(m_formMessage);

    auto *formActions = new QHBoxLayout;
    auto *clearBtn = Ui::button(QStringLiteral("Clear form"), QStringLiteral("link"));
    m_cancelEditBtn = Ui::button(QStringLiteral("Cancel editing"));
    m_saveBtn = Ui::button(QStringLiteral("Add hotel"), QStringLiteral("primary"));
    formActions->addWidget(clearBtn);
    formActions->addStretch(1);
    formActions->addWidget(m_cancelEditBtn);
    formActions->addWidget(m_saveBtn);
    fl->addLayout(formActions);
    body()->addWidget(form);

    // ---- options for the event
    body()->addWidget(Ui::label(QStringLiteral("Hotel options for this event"), QStringLiteral("sectionTitle")));
    m_model = new RowTableModel({QStringLiteral("Hotel"), QStringLiteral("Stars"), QStringLiteral("Distance"), QStringLiteral("Room type"),
                                 QStringLiteral("Board"), QStringLiteral("Net / night"), QStringLiteral("Rooms"), QStringLiteral("Valid until"),
                                 QStringLiteral("GTBeds ref"), QStringLiteral("State")},
                                this);
    m_model->setRightAligned({CDistance, CNet, CRooms});
    m_table = Ui::table(m_model, true);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_table->setTextElideMode(Qt::ElideRight);
    m_table->setToolTip(QStringLiteral("Double-click a draft hotel to edit it"));
    body()->addWidget(m_table);

    m_message = Ui::label(QString());
    m_message->setVisible(false);
    body()->addWidget(m_message);

    auto *actions = new QHBoxLayout;
    auto *editBtn = Ui::button(QStringLiteral("Edit selected"));
    auto *removeBtn = Ui::button(QStringLiteral("Remove selected"));
    m_submitBtn = Ui::button(QStringLiteral("Submit options to Sales"), QStringLiteral("primary"));
    actions->addWidget(editBtn);
    actions->addWidget(removeBtn);
    actions->addStretch(1);
    actions->addWidget(m_submitBtn);
    body()->addLayout(actions);

    connect(m_event, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_loading)
            Ui::guarded(this, [this] { loadEvent(); });
    });
    connect(clearBtn, &QPushButton::clicked, this, &AddOptionsPage::clearForm);
    connect(m_cancelEditBtn, &QPushButton::clicked, this, &AddOptionsPage::clearForm);
    connect(m_saveBtn, &QPushButton::clicked, this, &AddOptionsPage::saveForm);
    connect(m_hotel, &QLineEdit::returnPressed, this, &AddOptionsPage::saveForm);
    connect(editBtn, &QPushButton::clicked, this, &AddOptionsPage::editSelected);
    connect(m_table, &QTableView::doubleClicked, this, &AddOptionsPage::editSelected);
    connect(removeBtn, &QPushButton::clicked, this, &AddOptionsPage::removeSelected);
    connect(m_submitBtn, &QPushButton::clicked, this, &AddOptionsPage::submit);
}

int AddOptionsPage::currentEventId() const { return m_event->currentData().toInt(); }

void AddOptionsPage::refresh()
{
    const int keep = currentEventId();
    m_loading = true;
    m_event->clear();
    for (const auto &e : m_ctx.options->eventsNeedingOptions())
        m_event->addItem(QStringLiteral("%1  (%2, %3)").arg(e.name, e.clientName, EventStatus::label(e.status)), e.id);
    m_loading = false;
    const int idx = m_event->findData(keep);
    m_event->setCurrentIndex(idx >= 0 ? idx : 0);
    loadEvent();
}

void AddOptionsPage::focusEvent(int eventId)
{
    const int idx = m_event->findData(eventId);
    if (idx >= 0)
        m_event->setCurrentIndex(idx);
}

void AddOptionsPage::loadEvent()
{
    const int id = currentEventId();
    m_message->setVisible(false);
    if (id == 0) {
        m_eventInfo = Event{};
        m_summary->setText(QStringLiteral("No open events. The Manager sends new events from the Send event page."));
        m_options.clear();
        m_model->setRows({});
        m_submitBtn->setEnabled(false);
        clearForm();
        return;
    }
    m_eventInfo = m_ctx.events->event(id);
    const Event &e = m_eventInfo;
    m_summary->setText(QStringLiteral("%1. %2. Within %3 km. Options due %4.%5")
                           .arg(e.clientName, e.summaryLine())
                           .arg(e.maxDistanceKm, 0, 'f', 1)
                           .arg(Theme::date(e.optionsDue), e.notes.isEmpty() ? QString() : QStringLiteral(" Note: ") + e.notes));
    m_options = m_ctx.options->options(id);

    QVector<RowTableModel::Row> rows;
    int drafts = 0;
    for (const auto &o : m_options) {
        RowTableModel::Row r;
        r.id = o.id;
        r.cells = {o.hotel, QString(o.stars, QChar(0x2605)), QStringLiteral("%1 km").arg(o.distanceKm, 0, 'f', 1), o.roomType,
                   o.board, Theme::money(o.netRate, 2), o.roomsAvailable, Theme::date(o.validUntil),
                   o.gtbedsRef.isEmpty() ? QStringLiteral("—") : o.gtbedsRef,
                   o.submitted ? QStringLiteral("Submitted") : QStringLiteral("Draft")};
        r.colors.insert(CNet, Theme::Brass);
        r.colors.insert(CRef, Theme::Brass);
        r.colors.insert(CState, o.submitted ? Theme::Green : Theme::Amber);
        if (o.validUntil.isValid() && o.validUntil < QDate::currentDate())
            r.colors.insert(CValid, Theme::RedText);
        if (!o.submitted)
            ++drafts;
        rows << r;
    }
    m_model->setRows(rows);
    m_submitBtn->setEnabled(drafts > 0);
    m_submitBtn->setText(drafts > 0 ? QStringLiteral("Submit %1 option(s) to Sales").arg(drafts)
                                    : QStringLiteral("Submit options to Sales"));
    if (rows.isEmpty())
        Ui::setMessage(m_message, QStringLiteral("No hotels yet. Fill in the form above and click Add hotel."), true);
    clearForm();
}

void AddOptionsPage::clearForm()
{
    m_editingId = 0;
    m_formTitle->setText(QStringLiteral("Add a hotel"));
    m_saveBtn->setText(QStringLiteral("Add hotel"));
    m_cancelEditBtn->setVisible(false);
    m_formMessage->setVisible(false);
    m_hotel->clear();
    m_ref->clear();
    m_cancellation->clear();
    m_distance->setValue(0);
    m_net->setValue(0);
    // start from what the event asks for
    const Event &e = m_eventInfo;
    m_stars->setCurrentIndex(qMax(0, m_stars->findData(e.id ? e.stars : 4)));
    m_roomType->setText(e.roomType);
    m_board->setCurrentIndex(m_board->findData(QStringLiteral("BB")));
    m_rooms->setValue(e.rooms);
    m_validUntil->setDate(QDate::currentDate().addDays(7));
}

HotelOption AddOptionsPage::selectedOption() const
{
    const auto sel = m_table->selectionModel()->selectedRows();
    if (sel.isEmpty())
        return {};
    const int id = m_model->idAt(sel.first().row());
    for (const auto &o : m_options)
        if (o.id == id)
            return o;
    return {};
}

void AddOptionsPage::editSelected()
{
    const HotelOption o = selectedOption();
    if (o.id == 0) {
        Ui::setMessage(m_message, QStringLiteral("Select a hotel in the list first."), false);
        return;
    }
    if (o.submitted) {
        Ui::setMessage(m_message, QStringLiteral("%1 is already submitted to Sales, so it is locked.").arg(o.hotel), false);
        return;
    }
    m_editingId = o.id;
    m_formTitle->setText(QStringLiteral("Edit %1").arg(o.hotel));
    m_saveBtn->setText(QStringLiteral("Save changes"));
    m_cancelEditBtn->setVisible(true);
    m_formMessage->setVisible(false);
    m_hotel->setText(o.hotel);
    m_stars->setCurrentIndex(qMax(0, m_stars->findData(o.stars)));
    m_distance->setValue(o.distanceKm);
    m_roomType->setText(o.roomType);
    m_board->setCurrentIndex(qMax(0, m_board->findData(o.board)));
    m_net->setValue(o.netRate);
    m_rooms->setValue(o.roomsAvailable);
    m_validUntil->setDate(o.validUntil.isValid() ? o.validUntil : QDate::currentDate().addDays(7));
    m_ref->setText(o.gtbedsRef);
    m_cancellation->setText(o.cancellation);
    m_hotel->setFocus();
    ensureWidgetVisible(m_formTitle);
}

void AddOptionsPage::saveForm()
{
    const int eventId = currentEventId();
    if (eventId == 0)
        return;
    HotelOption o;
    o.id = m_editingId;
    o.eventId = eventId;
    o.hotel = m_hotel->text().trimmed();
    o.stars = m_stars->currentData().toInt();
    o.distanceKm = m_distance->value();
    o.roomType = m_roomType->text().trimmed();
    o.board = m_board->currentData().toString();
    o.netRate = m_net->value();
    o.roomsAvailable = m_rooms->value();
    o.validUntil = m_validUntil->date();
    o.gtbedsRef = m_ref->text().trimmed();
    o.cancellation = m_cancellation->text().trimmed();

    QStringList problems = o.validate();
    if (o.hotel.isEmpty() && !problems.contains(QStringLiteral("Type the hotel name.")))
        problems.prepend(QStringLiteral("Type the hotel name."));
    if (!problems.isEmpty()) {
        Ui::setMessage(m_formMessage, problems.join(QLatin1Char(' ')), false);
        return;
    }
    const bool editing = m_editingId != 0;
    const bool ok = Ui::guarded(this, [&] {
        if (editing)
            m_ctx.options->updateOption(o);
        else
            m_ctx.options->addOption(o);
    });
    if (!ok)
        return;
    Ui::guarded(this, [this] { loadEvent(); });
    Ui::setMessage(m_message, editing ? QStringLiteral("Saved the changes to %1.").arg(o.hotel)
                                      : QStringLiteral("Added %1. Add the next hotel, or submit the options to Sales.").arg(o.hotel),
                   true);
    m_hotel->setFocus();
}

void AddOptionsPage::removeSelected()
{
    const HotelOption o = selectedOption();
    if (o.id == 0) {
        Ui::setMessage(m_message, QStringLiteral("Select a hotel in the list first."), false);
        return;
    }
    if (o.submitted) {
        Ui::setMessage(m_message, QStringLiteral("Submitted options cannot be removed."), false);
        return;
    }
    if (!Ui::confirm(this, QStringLiteral("Remove hotel"), QStringLiteral("Remove %1 from this event?").arg(o.hotel), QStringLiteral("Remove")))
        return;
    if (Ui::guarded(this, [&] { m_ctx.options->removeOption(o.id); })) {
        Ui::guarded(this, [this] { loadEvent(); });
        Ui::setMessage(m_message, QStringLiteral("Removed %1.").arg(o.hotel), true);
    }
}

void AddOptionsPage::submit()
{
    if (currentEventId() == 0)
        return;
    int drafts = 0;
    for (const auto &o : m_options)
        if (!o.submitted)
            ++drafts;
    if (drafts == 0) {
        Ui::setMessage(m_message, QStringLiteral("There are no new hotels to submit."), false);
        return;
    }
    if (!Ui::confirm(this, QStringLiteral("Submit to Sales"),
                     QStringLiteral("Submit %1 hotel option(s) to Sales? Sales will see the hotels and net rates, and these "
                                    "options will be locked.").arg(drafts),
                     QStringLiteral("Submit to Sales")))
        return;
    int n = 0;
    if (Ui::guarded(this, [&] { n = m_ctx.options->submitToSales(currentEventId()); })) {
        Ui::guarded(this, [this] { loadEvent(); });
        Ui::setMessage(m_message, QStringLiteral("Sent to Sales. It now shows on the Sales dashboard with %1 new option(s).").arg(n), true);
        emit dataChanged();
    }
}
