#include "data/PgRepositories.h"

using Database::dateOrNull;
using Database::intOrNull;

QSqlQuery PgRepositories::run(const QString &sql, Database::Binds binds) { return Database::exec(sql, binds, m_conn); }

// ------------------------------------------------------------------ staff
namespace {
Staff readStaff(const QSqlQuery &q)
{
    Staff s;
    s.id = q.value(0).toInt();
    s.login = q.value(1).toString();
    s.fullName = q.value(2).toString();
    s.email = q.value(3).toString();
    s.team = teamFromKey(q.value(4).toString());
    s.active = q.value(5).toBool();
    return s;
}
}

Staff PgRepositories::currentStaff()
{
    auto q = run(QStringLiteral("SELECT s.id, s.login_name, s.full_name, s.email, app.my_team(), s.active "
                                "FROM app.staff s WHERE s.login_name = session_user"));
    if (!q.next())
        return {};
    return readStaff(q);
}

QVector<Staff> PgRepositories::allStaff()
{
    auto q = run(QStringLiteral("SELECT id, login_name, full_name, email, team, active FROM app.staff "
                                "WHERE NOT deleted ORDER BY CASE team WHEN 'manager' THEN 0 WHEN 'operations' THEN 1 ELSE 2 END, full_name"));
    QVector<Staff> out;
    while (q.next())
        out << readStaff(q);
    return out;
}

int PgRepositories::createStaff(const Staff &s, const QString &password)
{
    auto q = run(QStringLiteral("SELECT app.create_staff(:l, :n, :e, :t, :p)"),
                 {{":l", s.login.trimmed().toLower()}, {":n", s.fullName}, {":e", s.email}, {":t", teamKey(s.team)}, {":p", password}});
    q.next();
    return q.value(0).toInt();
}

void PgRepositories::changeTeam(int staffId, Team team)
{
    run(QStringLiteral("SELECT app.change_team(:s, :t)"), {{":s", staffId}, {":t", teamKey(team)}});
}

void PgRepositories::setActive(int staffId, bool active)
{
    run(QStringLiteral("SELECT app.set_staff_active(:s, :a)"), {{":s", staffId}, {":a", active}});
}

void PgRepositories::resetPassword(int staffId, const QString &password)
{
    run(QStringLiteral("SELECT app.reset_password(:s, :p)"), {{":s", staffId}, {":p", password}});
}

void PgRepositories::changeOwnPassword(const QString &password)
{
    run(QStringLiteral("SELECT app.change_my_password(:p)"), {{":p", password}});
}

void PgRepositories::deleteStaff(int staffId)
{
    run(QStringLiteral("SELECT app.delete_staff(:s)"), {{":s", staffId}});
}

// ------------------------------------------------------------------ events
int PgRepositories::sendEvent(const EventDraft &d)
{
    auto q = run(QStringLiteral("SELECT app.send_event(:client, :name, :city, :venue, :cin, :cout, :rooms, :rtype, :stars, "
                                ":budget, :km, :due, :notes, :ops, :sales)"),
                 {{":client", d.client}, {":name", d.name}, {":city", d.city}, {":venue", d.venue},
                  {":cin", d.checkIn}, {":cout", d.checkOut}, {":rooms", d.rooms}, {":rtype", d.roomType},
                  {":stars", d.stars}, {":budget", d.budgetPerNight}, {":km", d.maxDistanceKm},
                  {":due", d.optionsDue}, {":notes", d.notes}, {":ops", intOrNull(d.opsAssignee)},
                  {":sales", intOrNull(d.salesAssignee)}});
    q.next();
    return q.value(0).toInt();
}

QVector<Event> PgRepositories::loadEvents(const QString &where, Database::Binds binds)
{
    auto q = run(QStringLiteral(
                     "SELECT e.id, c.name, e.name, e.city, e.venue, e.check_in, e.check_out, e.rooms_needed, e.room_type, "
                     "e.star_rating, e.budget_per_night, e.max_distance_km, e.options_due, e.notes, e.status, "
                     "coalesce(e.ops_assignee, 0), coalesce(e.sales_assignee, 0), e.created_at, e.submitted_at, "
                     "e.confirmed_at, coalesce(e.submitted_by, 0), "
                     "(SELECT count(*) FROM app.hotel_options o WHERE o.event_id = e.id AND o.submitted), "
                     "(SELECT count(*) FROM app.hotel_options o WHERE o.event_id = e.id AND NOT o.submitted) "
                     "FROM app.events e JOIN app.clients c ON c.id = e.client_id %1 ORDER BY e.check_in, e.id")
                     .arg(where),
                 binds);
    QVector<Event> out;
    while (q.next()) {
        Event e;
        e.id = q.value(0).toInt();
        e.clientName = q.value(1).toString();
        e.name = q.value(2).toString();
        e.city = q.value(3).toString();
        e.venue = q.value(4).toString();
        e.checkIn = q.value(5).toDate();
        e.checkOut = q.value(6).toDate();
        e.rooms = q.value(7).toInt();
        e.roomType = q.value(8).toString();
        e.stars = q.value(9).toInt();
        e.budgetPerNight = q.value(10).toDouble();
        e.maxDistanceKm = q.value(11).toDouble();
        e.optionsDue = q.value(12).toDate();
        e.notes = q.value(13).toString();
        e.status = q.value(14).toString();
        e.opsAssignee = q.value(15).toInt();
        e.salesAssignee = q.value(16).toInt();
        e.createdAt = q.value(17).toDateTime();
        e.submittedAt = q.value(18).toDateTime();
        e.confirmedAt = q.value(19).toDateTime();
        e.submittedBy = q.value(20).toInt();
        e.submittedOptions = q.value(21).toInt();
        e.draftOptions = q.value(22).toInt();
        out << e;
    }
    return out;
}

QVector<Event> PgRepositories::events() { return loadEvents(QString(), {}); }

Event PgRepositories::event(int id)
{
    const auto list = loadEvents(QStringLiteral("WHERE e.id = :id"), {{":id", id}});
    if (list.isEmpty())
        throw DomainError(QStringLiteral("Event not found, or you cannot see it."));
    return list.first();
}

void PgRepositories::cancelEvent(int id, const QString &reason)
{
    run(QStringLiteral("SELECT app.cancel_event(:id, :r)"), {{":id", id}, {":r", reason}});
}

QStringList PgRepositories::clientNames()
{
    auto q = run(QStringLiteral("SELECT name FROM app.clients ORDER BY name"));
    QStringList out;
    while (q.next())
        out << q.value(0).toString();
    return out;
}

// ------------------------------------------------------------------ hotel options
QVector<HotelOption> PgRepositories::optionsForEvent(int eventId)
{
    auto q = run(QStringLiteral("SELECT id, event_id, hotel_name, stars, distance_km, room_type, board, net_rate, "
                                "rooms_available, rate_valid_until, gtbeds_ref, cancellation_policy, submitted "
                                "FROM app.hotel_options WHERE event_id = :e ORDER BY submitted DESC, net_rate, id"),
                 {{":e", eventId}});
    QVector<HotelOption> out;
    while (q.next()) {
        HotelOption o;
        o.id = q.value(0).toInt();
        o.eventId = q.value(1).toInt();
        o.hotel = q.value(2).toString();
        o.stars = q.value(3).toInt();
        o.distanceKm = q.value(4).toDouble();
        o.roomType = q.value(5).toString();
        o.board = q.value(6).toString();
        o.netRate = q.value(7).toDouble();
        o.roomsAvailable = q.value(8).toInt();
        o.validUntil = q.value(9).toDate();
        o.gtbedsRef = q.value(10).toString();
        o.cancellation = q.value(11).toString();
        o.submitted = q.value(12).toBool();
        out << o;
    }
    return out;
}

int PgRepositories::addOption(const HotelOption &o)
{
    auto q = run(QStringLiteral("SELECT app.add_option(:e, :h, :s, :km, :room, :board, :net, :rooms, :valid, :ref, :cancel)"),
                 {{":e", o.eventId}, {":h", o.hotel}, {":s", o.stars}, {":km", o.distanceKm}, {":room", o.roomType},
                  {":board", o.board}, {":net", o.netRate}, {":rooms", o.roomsAvailable},
                  {":valid", dateOrNull(o.validUntil)}, {":ref", o.gtbedsRef}, {":cancel", o.cancellation}});
    q.next();
    return q.value(0).toInt();
}

void PgRepositories::updateOption(const HotelOption &o)
{
    run(QStringLiteral("SELECT app.update_option(:id, :h, :s, :km, :room, :board, :net, :rooms, :valid, :ref, :cancel)"),
        {{":id", o.id}, {":h", o.hotel}, {":s", o.stars}, {":km", o.distanceKm}, {":room", o.roomType},
         {":board", o.board}, {":net", o.netRate}, {":rooms", o.roomsAvailable},
         {":valid", dateOrNull(o.validUntil)}, {":ref", o.gtbedsRef}, {":cancel", o.cancellation}});
}

void PgRepositories::deleteOption(int optionId)
{
    run(QStringLiteral("SELECT app.delete_option(:id)"), {{":id", optionId}});
}

int PgRepositories::submitOptions(int eventId)
{
    auto q = run(QStringLiteral("SELECT app.submit_options(:e)"), {{":e", eventId}});
    q.next();
    return q.value(0).toInt();
}

int PgRepositories::attachFile(int eventId, const QString &fileName, const QByteArray &content)
{
    auto q = run(QStringLiteral("SELECT app.attach_file(:e, :n, :c)"), {{":e", eventId}, {":n", fileName}, {":c", content}});
    q.next();
    return q.value(0).toInt();
}

QVector<AttachedFile> PgRepositories::files(int eventId)
{
    auto q = run(QStringLiteral("SELECT id, event_id, file_name, octet_length(content), uploaded_at FROM app.option_files "
                                "WHERE event_id = :e ORDER BY uploaded_at DESC"),
                 {{":e", eventId}});
    QVector<AttachedFile> out;
    while (q.next())
        out << AttachedFile{q.value(0).toInt(), q.value(1).toInt(), q.value(2).toString(), q.value(3).toInt(),
                            q.value(4).toDateTime()};
    return out;
}

QByteArray PgRepositories::fileContent(int fileId)
{
    auto q = run(QStringLiteral("SELECT content FROM app.option_files WHERE id = :id"), {{":id", fileId}});
    if (!q.next())
        throw DomainError(QStringLiteral("File not found."));
    return q.value(0).toByteArray();
}

// ------------------------------------------------------------------ quotations
int PgRepositories::saveQuotation(int eventId, const QVector<QuoteLineInput> &lines, const QString &notes)
{
    QVector<int> ids, rooms;
    QVector<double> markups;
    QVector<QDate> ins, outs;
    for (const auto &l : lines) {
        ids << l.optionId;
        rooms << l.rooms;
        markups << l.markupPct;
        ins << l.checkIn;
        outs << l.checkOut;
    }
    auto q = run(QStringLiteral("SELECT app.save_quotation(:e, CAST(:ids AS int[]), CAST(:rooms AS int[]), "
                                "CAST(:m AS numeric[]), :notes, CAST(:ins AS date[]), CAST(:outs AS date[]))"),
                 {{":e", eventId}, {":ids", Database::intArray(ids)}, {":rooms", Database::intArray(rooms)},
                  {":m", Database::numericArray(markups)}, {":notes", notes},
                  {":ins", Database::dateArray(ins)}, {":outs", Database::dateArray(outs)}});
    q.next();
    return q.value(0).toInt();
}

QVector<Quotation> PgRepositories::quotations(int eventId)
{
    auto q = run(QStringLiteral("SELECT id, event_id, status, notes, created_at, sent_at, accepted_at FROM app.quotations "
                                "WHERE (:e1 = 0 OR event_id = :e2) ORDER BY id"),
                 {{":e1", eventId}, {":e2", eventId}});
    QVector<Quotation> out;
    while (q.next()) {
        Quotation qt;
        qt.id = q.value(0).toInt();
        qt.eventId = q.value(1).toInt();
        qt.status = q.value(2).toString();
        qt.notes = q.value(3).toString();
        qt.createdAt = q.value(4).toDateTime();
        qt.sentAt = q.value(5).toDateTime();
        qt.acceptedAt = q.value(6).toDateTime();
        out << qt;
    }
    auto l = run(QStringLiteral("SELECT l.id, l.quotation_id, l.option_id, o.hotel_name, o.room_type, o.board, o.stars, "
                                "l.rooms, l.markup_pct, l.net_rate, l.client_rate, l.check_in, l.check_out "
                                "FROM app.quotation_lines l JOIN app.quotations q ON q.id = l.quotation_id "
                                "JOIN app.hotel_options o ON o.id = l.option_id "
                                "WHERE (:e1 = 0 OR q.event_id = :e2) ORDER BY l.id"),
                 {{":e1", eventId}, {":e2", eventId}});
    while (l.next()) {
        QuotationLine line;
        line.id = l.value(0).toInt();
        const int qid = l.value(1).toInt();
        line.optionId = l.value(2).toInt();
        line.hotel = l.value(3).toString();
        line.roomType = l.value(4).toString();
        line.board = l.value(5).toString();
        line.stars = l.value(6).toInt();
        line.rooms = l.value(7).toInt();
        line.markupPct = l.value(8).toDouble();
        line.netRate = l.value(9).toDouble();
        line.clientRate = l.value(10).toDouble();
        line.checkIn = l.value(11).toDate();
        line.checkOut = l.value(12).toDate();
        for (auto &qt : out)
            if (qt.id == qid)
                qt.lines << line;
    }
    return out;
}

void PgRepositories::markSent(int quotationId)
{
    run(QStringLiteral("SELECT app.mark_quote_sent(:q)"), {{":q", quotationId}});
}

void PgRepositories::confirmDeal(int quotationId)
{
    run(QStringLiteral("SELECT app.confirm_deal(:q)"), {{":q", quotationId}});
}

void PgRepositories::replaceFailedBooking(int bookingId, int optionId, double markupPct)
{
    run(QStringLiteral("SELECT app.replace_failed_booking(:b, :o, :m)"), {{":b", bookingId}, {":o", optionId}, {":m", markupPct}});
}

// ------------------------------------------------------------------ bookings
QVector<Booking> PgRepositories::bookings()
{
    auto q = run(QStringLiteral(
        "SELECT b.id, b.event_id, e.name, c.name, b.check_in, b.check_out, b.hotel_name, b.room_type, b.rooms, "
        "b.quoted_net, b.status, b.gtbeds_booking_ref, b.hotel_confirmation, coalesce(b.booked_net, -1), "
        "b.free_cancel_until, b.gtbeds_pay_by, b.guest_names, b.note, (e.status = 'cancelled') "
        "FROM app.bookings b JOIN app.events e ON e.id = b.event_id JOIN app.clients c ON c.id = e.client_id "
        "ORDER BY (b.status = 'to_book') DESC, e.check_in, b.id"));
    QVector<Booking> out;
    while (q.next()) {
        Booking b;
        b.id = q.value(0).toInt();
        b.eventId = q.value(1).toInt();
        b.eventName = q.value(2).toString();
        b.clientName = q.value(3).toString();
        b.checkIn = q.value(4).toDate();
        b.checkOut = q.value(5).toDate();
        b.hotel = q.value(6).toString();
        b.roomType = q.value(7).toString();
        b.rooms = q.value(8).toInt();
        b.quotedNet = q.value(9).toDouble();
        b.status = q.value(10).toString();
        b.gtbedsRef = q.value(11).toString();
        b.hotelConfirmation = q.value(12).toString();
        b.bookedNet = q.value(13).toDouble();
        b.freeCancelUntil = q.value(14).toDate();
        b.gtbedsPayBy = q.value(15).toDate();
        b.guestNames = q.value(16).toString();
        b.note = q.value(17).toString();
        b.eventCancelled = q.value(18).toBool();
        out << b;
    }
    return out;
}

QVector<BookingState> PgRepositories::bookingStates(int eventId)
{
    auto q = run(QStringLiteral("SELECT id, event_id, coalesce(option_id, 0), hotel_name, room_type, rooms, status, note "
                                "FROM app.v_booking_status WHERE (:e1 = 0 OR event_id = :e2) ORDER BY id"),
                 {{":e1", eventId}, {":e2", eventId}});
    QVector<BookingState> out;
    while (q.next())
        out << BookingState{q.value(0).toInt(), q.value(1).toInt(), q.value(2).toInt(), q.value(3).toString(),
                            q.value(4).toString(), q.value(5).toInt(), q.value(6).toString(), q.value(7).toString()};
    return out;
}

bool PgRepositories::recordBooking(const BookingRecord &r)
{
    auto q = run(QStringLiteral("SELECT app.record_booking(:b, :ref, :conf, :net, :rooms, :fc, :pay, :guests)"),
                 {{":b", r.bookingId}, {":ref", r.gtbedsRef}, {":conf", r.hotelConfirmation}, {":net", r.bookedNet},
                  {":rooms", r.rooms}, {":fc", dateOrNull(r.freeCancelUntil)}, {":pay", dateOrNull(r.gtbedsPayBy)},
                  {":guests", r.guestNames}});
    q.next();
    return q.value(0).toBool();
}

void PgRepositories::markUnavailable(int bookingId, const QString &note)
{
    run(QStringLiteral("SELECT app.mark_unavailable(:b, :n)"), {{":b", bookingId}, {":n", note}});
}

// ------------------------------------------------------------------ finance
QVector<EventFinance> PgRepositories::eventFinance()
{
    auto q = run(QStringLiteral(
        "SELECT e.id, e.name, c.name, e.status, e.check_in, i.amount, "
        " coalesce((SELECT sum(coalesce(b.booked_net, b.quoted_net) * b.rooms * (b.check_out - b.check_in)) "
        "           FROM app.bookings b WHERE b.event_id = e.id AND b.status IN ('to_book', 'confirmed')), 0), "
        " coalesce((SELECT sum(p.amount) FROM app.payments p WHERE p.event_id = e.id AND p.direction = 'from_client'), 0), "
        " coalesce((SELECT sum(p.amount) FROM app.payments p WHERE p.event_id = e.id AND p.direction = 'to_gtbeds'), 0), "
        " i.due_date, "
        " (SELECT min(b.gtbeds_pay_by) FROM app.bookings b WHERE b.event_id = e.id AND b.status = 'confirmed') "
        "FROM app.events e JOIN app.clients c ON c.id = e.client_id JOIN app.invoices i ON i.event_id = e.id "
        "ORDER BY e.check_in"));
    QVector<EventFinance> out;
    while (q.next()) {
        EventFinance f;
        f.eventId = q.value(0).toInt();
        f.eventName = q.value(1).toString();
        f.clientName = q.value(2).toString();
        f.status = q.value(3).toString();
        f.checkIn = q.value(4).toDate();
        f.revenue = q.value(5).toDouble();
        f.cost = q.value(6).toDouble();
        f.receivedFromClient = q.value(7).toDouble();
        f.paidToGtbeds = q.value(8).toDouble();
        f.clientDueDate = q.value(9).toDate();
        f.gtbedsPayBy = q.value(10).toDate();
        if (f.status == EventStatus::Cancelled)
            f.revenue = f.cost = 0;
        out << f;
    }
    return out;
}

QVector<Payment> PgRepositories::payments()
{
    auto q = run(QStringLiteral("SELECT p.id, p.direction, p.event_id, e.name, coalesce(p.booking_id, 0), p.amount, p.paid_on, "
                                "p.method, p.reference FROM app.payments p JOIN app.events e ON e.id = p.event_id "
                                "ORDER BY p.paid_on DESC, p.id DESC"));
    QVector<Payment> out;
    while (q.next())
        out << Payment{q.value(0).toInt(), q.value(1).toString(), q.value(2).toInt(), q.value(3).toString(),
                       q.value(4).toInt(), q.value(5).toDouble(), q.value(6).toDate(), q.value(7).toString(),
                       q.value(8).toString()};
    return out;
}

int PgRepositories::recordPayment(const Payment &p)
{
    auto q = run(QStringLiteral("SELECT app.record_payment(:d, :e, :b, :a, :on, :m, :r)"),
                 {{":d", p.direction}, {":e", p.eventId}, {":b", intOrNull(p.bookingId)}, {":a", p.amount},
                  {":on", dateOrNull(p.paidOn)}, {":m", p.method}, {":r", p.reference}});
    q.next();
    return q.value(0).toInt();
}

// ------------------------------------------------------------------ activity
QVector<Activity> PgRepositories::activity(const QDateTime &since, int limit)
{
    auto q = run(QStringLiteral("SELECT a.at, coalesce(a.staff_id, 0), coalesce(s.full_name, ''), a.team, a.kind, "
                                "coalesce(a.event_id, 0), a.summary, a.is_task FROM app.activity_log a "
                                "LEFT JOIN app.staff s ON s.id = a.staff_id WHERE a.at >= :since "
                                "ORDER BY a.at DESC LIMIT :lim"),
                 {{":since", since}, {":lim", limit}});
    QVector<Activity> out;
    while (q.next())
        out << Activity{q.value(0).toDateTime(), q.value(1).toInt(), q.value(2).toString(), q.value(3).toString(),
                        q.value(4).toString(), q.value(5).toInt(), q.value(6).toString(), q.value(7).toBool()};
    return out;
}
