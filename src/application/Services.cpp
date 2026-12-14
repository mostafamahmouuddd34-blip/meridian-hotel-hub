#include "application/Services.h"
#include "domain/Scoring.h"
#include <QHash>
#include <QLocale>
#include <QSet>
#include <algorithm>

namespace {
const QLocale kEn(QLocale::English);
QString shortDate(const QDate &d) { return kEn.toString(d, QStringLiteral("d MMM")); }

void throwIfInvalid(const QStringList &errors)
{
    if (!errors.isEmpty())
        throw DomainError(errors.join(QLatin1Char('\n')));
}
}

// ============================================================== EventService
int EventService::sendEvent(const EventDraft &draft)
{
    m_session.require({Team::Manager});
    throwIfInvalid(draft.validate());
    return m_events.sendEvent(draft);
}

void EventService::cancelEvent(int eventId, const QString &reason)
{
    m_session.require({Team::Manager});
    m_events.cancelEvent(eventId, reason);
}

QVector<Event> EventService::events()
{
    m_session.require({Team::Operations, Team::Sales});
    return m_events.events();
}

Event EventService::event(int id)
{
    m_session.require({Team::Operations, Team::Sales});
    return m_events.event(id);
}

QStringList EventService::clientNames()
{
    m_session.require({Team::Manager});
    return m_events.clientNames();
}

QVector<Staff> EventService::staffInTeam(Team team)
{
    m_session.require({Team::Manager});
    QVector<Staff> out;
    for (const auto &s : m_staff.allStaff())
        if (s.team == team && s.active)
            out << s;
    return out;
}

// ============================================================== OptionService
QVector<Event> OptionService::eventsNeedingOptions()
{
    m_session.require({Team::Operations});
    QVector<Event> out;
    for (const auto &e : m_events.events())
        if (e.status != EventStatus::Cancelled && e.status != EventStatus::Booked)
            out << e;
    return out;
}

QVector<HotelOption> OptionService::options(int eventId)
{
    m_session.require({Team::Operations});
    return m_options.optionsForEvent(eventId);
}

int OptionService::addOption(const HotelOption &o)
{
    m_session.require({Team::Operations});
    throwIfInvalid(o.validate());
    return m_options.addOption(o);
}

void OptionService::updateOption(const HotelOption &o)
{
    m_session.require({Team::Operations});
    throwIfInvalid(o.validate());
    if (o.submitted)
        throw DomainError(QStringLiteral("Submitted options cannot be edited."));
    m_options.updateOption(o);
}

void OptionService::removeOption(int optionId)
{
    m_session.require({Team::Operations});
    m_options.deleteOption(optionId);
}

int OptionService::submitToSales(int eventId)
{
    m_session.require({Team::Operations});
    return m_options.submitOptions(eventId);
}

int OptionService::attachFile(int eventId, const QString &fileName, const QByteArray &content)
{
    m_session.require({Team::Operations});
    if (content.isEmpty())
        throw DomainError(QStringLiteral("The file is empty."));
    if (content.size() > 20 * 1024 * 1024)
        throw DomainError(QStringLiteral("File is larger than 20 MB."));
    return m_options.attachFile(eventId, fileName, content);
}

QVector<AttachedFile> OptionService::files(int eventId)
{
    m_session.require({Team::Operations});
    return m_options.files(eventId);
}

QByteArray OptionService::fileContent(int fileId)
{
    m_session.require({Team::Operations});
    return m_options.fileContent(fileId);
}

QVector<TodoItem> OptionService::todo(const QDate &today)
{
    m_session.require({Team::Operations});
    QVector<TodoItem> items;
    const auto events = m_events.events();
    QHash<int, Event> byId;
    for (const auto &e : events)
        byId.insert(e.id, e);

    // Confirmed deals waiting to be booked (most urgent)
    QHash<int, QPair<int, int>> toBook;   // event -> (hotels, rooms)
    for (const auto &b : m_bookings.bookings()) {
        if (b.status != QLatin1String("to_book"))
            continue;
        auto &v = toBook[b.eventId];
        v.first += 1;
        v.second += b.rooms;
    }
    for (auto it = toBook.cbegin(); it != toBook.cend(); ++it) {
        const Event e = byId.value(it.key());
        TodoItem t;
        t.title = QStringLiteral("Deal confirmed: book %1").arg(e.name);
        t.detail = QStringLiteral("From Sales. %1 hotel(s), %2 rooms in %3").arg(it.value().first).arg(it.value().second).arg(e.city);
        t.action = QStringLiteral("Book in GTBeds");
        t.target = Page::Bookings;
        t.eventId = e.id;
        t.urgent = true;
        t.due = e.checkIn;
        items << t;
    }

    for (const auto &e : events) {
        if (e.status == EventStatus::Sent) {
            TodoItem t;
            t.title = QStringLiteral("New event: %1").arg(e.name);
            t.detail = QStringLiteral("From the Manager. Submit hotel options by %1%2")
                           .arg(shortDate(e.optionsDue), e.optionsDue < today ? QStringLiteral(" (overdue)") : QString());
            t.action = QStringLiteral("Add options");
            t.target = Page::AddOptions;
            t.eventId = e.id;
            t.urgent = today.daysTo(e.optionsDue) <= 2;
            t.due = e.optionsDue;
            items << t;
        } else if (e.draftOptions > 0 && e.status != EventStatus::Cancelled && e.status != EventStatus::Booked) {
            TodoItem t;
            t.title = QStringLiteral("Submit new options for %1").arg(e.name);
            t.detail = QStringLiteral("%1 draft option(s) not yet sent to Sales").arg(e.draftOptions);
            t.action = QStringLiteral("Submit");
            t.target = Page::AddOptions;
            t.eventId = e.id;
            t.due = today;
            items << t;
        }
    }

    // GTBeds rates about to expire on events still being sold
    for (const auto &e : events) {
        if (e.status != EventStatus::OptionsSubmitted && e.status != EventStatus::Quoted)
            continue;
        QStringList hotels;
        QDate first;
        for (const auto &o : m_options.optionsForEvent(e.id)) {
            if (o.validUntil.isValid() && today.daysTo(o.validUntil) <= 2) {
                hotels << o.hotel;
                if (!first.isValid() || o.validUntil < first)
                    first = o.validUntil;
            }
        }
        if (hotels.isEmpty())
            continue;
        TodoItem t;
        t.title = QStringLiteral("Recheck %1 rates").arg(hotels.join(QStringLiteral(" and ")));
        t.detail = QStringLiteral("%1. GTBeds rate expires %2").arg(e.name, shortDate(first));
        t.action = QStringLiteral("Recheck");
        t.target = Page::AddOptions;
        t.eventId = e.id;
        t.due = first;
        items << t;
    }
    std::stable_sort(items.begin(), items.end(), [](const TodoItem &a, const TodoItem &b) {
        if (a.urgent != b.urgent) return a.urgent;
        return a.due < b.due;
    });
    return items;
}

// ============================================================== QuotationService
QVector<Event> QuotationService::eventsWithOptions()
{
    m_session.require({Team::Sales});
    QVector<Event> out;
    for (const auto &e : m_events.events())
        if (e.submittedAt.isValid() && e.status != EventStatus::Cancelled)
            out << e;
    return out;
}

QVector<HotelOption> QuotationService::submittedOptions(int eventId)
{
    m_session.require({Team::Sales});
    QVector<HotelOption> out;
    for (const auto &o : m_options.optionsForEvent(eventId))
        if (o.submitted)
            out << o;
    return out;
}

QVector<QuotationLine> QuotationService::previewLines(int eventId, const QVector<QuoteLineInput> &inputs)
{
    m_session.require({Team::Sales});
    QHash<int, HotelOption> opts;
    for (const auto &o : submittedOptions(eventId))
        opts.insert(o.id, o);
    QVector<QuotationLine> lines;
    for (const auto &in : inputs) {
        if (!opts.contains(in.optionId))
            continue;
        const HotelOption o = opts.value(in.optionId);
        QuotationLine l;
        l.optionId = o.id;
        l.hotel = o.hotel;
        l.roomType = o.roomType;
        l.board = o.board;
        l.stars = o.stars;
        l.rooms = in.rooms;
        l.markupPct = in.markupPct;
        l.netRate = o.netRate;
        l.clientRate = Pricing::clientRate(o.netRate, in.markupPct);
        l.checkIn = in.checkIn;
        l.checkOut = in.checkOut;
        lines << l;
    }
    return lines;
}

int QuotationService::saveQuotation(int eventId, const QVector<QuoteLineInput> &lines, const QString &notes)
{
    m_session.require({Team::Sales});
    if (lines.isEmpty())
        throw DomainError(QStringLiteral("Include at least one hotel."));
    for (const auto &l : lines) {
        if (l.rooms <= 0) throw DomainError(QStringLiteral("Rooms must be more than zero for every included hotel."));
        if (l.markupPct < 0) throw DomainError(QStringLiteral("Markup cannot be negative."));
        if (l.checkIn.isValid() != l.checkOut.isValid() || (l.checkIn.isValid() && l.checkOut <= l.checkIn))
            throw DomainError(QStringLiteral("Check-out must be after check-in for every included hotel."));
    }
    return m_quotes.saveQuotation(eventId, lines, notes);
}

QVector<Quotation> QuotationService::quotations(int eventId)
{
    m_session.require({Team::Sales});
    return m_quotes.quotations(eventId);
}

Quotation QuotationService::currentQuotation(int eventId)
{
    m_session.require({Team::Sales});
    Quotation best;
    for (const auto &q : m_quotes.quotations(eventId))
        if (q.status != QLatin1String("superseded") && q.id > best.id)
            best = q;
    return best;
}

void QuotationService::markSent(int quotationId)
{
    m_session.require({Team::Sales});
    m_quotes.markSent(quotationId);
}

void QuotationService::confirmDeal(int quotationId)
{
    m_session.require({Team::Sales});
    m_quotes.confirmDeal(quotationId);
}

QVector<BookingState> QuotationService::bookingStates(int eventId)
{
    m_session.require({Team::Sales});
    return m_bookings.bookingStates(eventId);
}

void QuotationService::offerAlternative(int bookingId, int optionId, double markupPct)
{
    m_session.require({Team::Sales});
    if (markupPct < 0)
        throw DomainError(QStringLiteral("Markup cannot be negative."));
    m_quotes.replaceFailedBooking(bookingId, optionId, markupPct);
}

QVector<TodoItem> QuotationService::todo(const QDate &today)
{
    m_session.require({Team::Sales});
    QVector<TodoItem> items;
    const auto events = eventsWithOptions();
    QHash<int, Event> byId;
    for (const auto &e : events)
        byId.insert(e.id, e);

    for (const auto &s : m_bookings.bookingStates(0)) {
        if (s.status != QLatin1String("failed"))
            continue;
        const Event e = byId.value(s.eventId);
        TodoItem t;
        t.title = QStringLiteral("Offer an alternative to %1").arg(s.hotel);
        t.detail = QStringLiteral("%1: not available in GTBeds. %2").arg(e.name, s.note);
        t.action = QStringLiteral("Offer alternative");
        t.target = Page::ConfirmDeals;
        t.eventId = s.eventId;
        t.bookingId = s.id;
        t.urgent = true;
        t.due = today;
        items << t;
    }
    for (const auto &e : events) {
        if (e.status == EventStatus::OptionsSubmitted) {
            TodoItem t;
            t.title = QStringLiteral("Options ready: quote %1").arg(e.name);
            t.detail = QStringLiteral("%1. %2 hotel option(s) from Operations").arg(e.clientName).arg(e.submittedOptions);
            t.action = QStringLiteral("Build quotation");
            t.target = Page::Quotations;
            t.eventId = e.id;
            t.due = e.submittedAt.date().addDays(2);
            t.urgent = t.due <= today;
            items << t;
        } else if (e.status == EventStatus::Quoted) {
            TodoItem t;
            t.title = QStringLiteral("Follow up: %1").arg(e.name);
            t.detail = QStringLiteral("Quotation sent to %1. Confirm the deal when they accept").arg(e.clientName);
            t.action = QStringLiteral("Confirm deal");
            t.target = Page::ConfirmDeals;
            t.eventId = e.id;
            t.due = e.checkIn;
            items << t;
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const TodoItem &a, const TodoItem &b) {
        if (a.urgent != b.urgent) return a.urgent;
        return a.due < b.due;
    });
    return items;
}

// ============================================================== BookingService
QVector<Booking> BookingService::bookings()
{
    m_session.require({Team::Operations});
    return m_bookings.bookings();
}

bool BookingService::recordBooking(const BookingRecord &r)
{
    m_session.require({Team::Operations});
    QStringList e;
    if (r.gtbedsRef.trimmed().isEmpty()) e << QStringLiteral("Type the GTBeds booking reference.");
    if (r.bookedNet <= 0) e << QStringLiteral("Type the net rate you booked.");
    if (r.rooms <= 0) e << QStringLiteral("Rooms must be more than zero.");
    throwIfInvalid(e);
    return m_bookings.recordBooking(r);
}

void BookingService::markUnavailable(int bookingId, const QString &note)
{
    m_session.require({Team::Operations});
    m_bookings.markUnavailable(bookingId, note);
}

// ============================================================== FinanceService
QVector<EventFinance> FinanceService::eventFinance()
{
    m_session.require({Team::Manager});
    return m_finance.eventFinance();
}

FinanceTotals FinanceService::totals(const QVector<EventFinance> &rows) const
{
    FinanceTotals t;
    for (const auto &r : rows) {
        if (r.status == EventStatus::Cancelled)
            continue;
        t.clientsOwe += std::max(0.0, r.clientOwes());
        t.owedToGtbeds += std::max(0.0, r.owedToGtbeds());
        t.revenue += r.revenue;
        t.cost += r.cost;
    }
    return t;
}

QVector<Payment> FinanceService::payments()
{
    m_session.require({Team::Manager});
    return m_finance.payments();
}

int FinanceService::recordPayment(const Payment &p)
{
    m_session.require({Team::Manager});
    if (p.amount <= 0)
        throw DomainError(QStringLiteral("Amount must be more than zero."));
    if (p.eventId <= 0)
        throw DomainError(QStringLiteral("Pick the event."));
    return m_finance.recordPayment(p);
}

QVector<Booking> FinanceService::costAlerts()
{
    m_session.require({Team::Manager});
    QVector<Booking> out;
    for (const auto &b : m_bookings.bookings())
        if (b.needsCostAlert())
            out << b;
    return out;
}

// ============================================================== TeamService
PersonPerformance computePerformance(const Staff &person, const QDate &today, const QVector<Event> &events,
                                     const QVector<Booking> &bookings, const QVector<BookingState> &states,
                                     const QVector<EventFinance> &finance, const QVector<Activity> &activity)
{
    PersonPerformance p;
    p.staff = person;
    QHash<int, Event> byId;
    for (const auto &e : events)
        byId.insert(e.id, e);

    QSet<int> dealEvents;
    for (const auto &a : activity) {
        if (a.staffId != person.id)
            continue;
        if (a.at.date() == today)
            p.today << a;
        if (a.isTask) {
            ++p.completedTotal;
            const qint64 ago = a.at.date().daysTo(today);
            if (ago >= 0 && ago < 7)
                ++p.completedLast7[6 - ago];
        }
        if (a.kind == QLatin1String("booking_recorded")) ++p.bookingsRecorded;
        if (a.kind == QLatin1String("quote_sent")) ++p.quotesSent;
        if (a.kind == QLatin1String("deal_confirmed")) {
            ++p.dealsConfirmed;
            dealEvents.insert(a.eventId);
        }
    }

    int overdue = 0;
    auto addPending = [&](const QString &title, const QString &detail, const QDate &due) {
        PendingTask t{title, detail, due, due.isValid() && due < today};
        if (t.overdue) ++overdue;
        p.pending << t;
    };

    if (person.team == Team::Operations) {
        int submittedCount = 0, onTime = 0;
        double hours = 0;
        for (const auto &e : events) {
            if (e.submittedBy == person.id && e.submittedAt.isValid()) {
                ++submittedCount;
                p.optionsSubmitted += e.submittedOptions;
                hours += e.createdAt.secsTo(e.submittedAt) / 3600.0;
                if (e.submittedAt.date() <= e.optionsDue) ++onTime;
            }
            if (e.status == EventStatus::Sent && e.opsAssignee == person.id)
                addPending(QStringLiteral("Add options: %1").arg(e.name), e.city, e.optionsDue);
        }
        for (const auto &b : bookings) {
            const Event e = byId.value(b.eventId);
            if (b.status == QLatin1String("to_book") && e.opsAssignee == person.id)
                addPending(QStringLiteral("Book %1").arg(b.hotel), e.name,
                           e.confirmedAt.isValid() ? e.confirmedAt.date().addDays(2) : today);
        }
        p.avgHoursToSubmit = submittedCount ? hours / submittedCount : 0;
        p.onTimePct = submittedCount ? 100.0 * onTime / submittedCount : 100.0;
    } else if (person.team == Team::Sales) {
        for (const auto &e : events) {
            if (e.salesAssignee != person.id)
                continue;
            if (e.status == EventStatus::OptionsSubmitted)
                addPending(QStringLiteral("Quote %1").arg(e.name), e.clientName, e.submittedAt.date().addDays(2));
            else if (e.status == EventStatus::Quoted)
                addPending(QStringLiteral("Follow up %1").arg(e.name), e.clientName, e.checkIn.addDays(-60));
        }
        for (const auto &s : states) {
            const Event e = byId.value(s.eventId);
            if (s.status == QLatin1String("failed") && e.salesAssignee == person.id)
                addPending(QStringLiteral("Offer alternative to %1").arg(s.hotel), e.name, today);
        }
        for (const auto &f : finance)
            if (dealEvents.contains(f.eventId))
                p.valueWon += f.revenue;
        p.winRatePct = p.quotesSent ? std::min(100.0, 100.0 * p.dealsConfirmed / p.quotesSent)
                                    : (p.dealsConfirmed ? 100.0 : 0.0);
    }
    int last7 = 0;
    for (int n : p.completedLast7)
        last7 += n;
    p.score = Scoring::score(person.team, p.onTimePct, p.winRatePct, last7, overdue);
    std::sort(p.today.begin(), p.today.end(), [](const Activity &a, const Activity &b) { return a.at > b.at; });
    return p;
}

QVector<PersonPerformance> TeamService::performance(const QDate &today)
{
    m_session.require({Team::Manager});
    const auto staff = m_staff.allStaff();
    const auto events = m_events.events();
    const auto bookings = m_bookings.bookings();
    const auto states = m_bookings.bookingStates(0);
    const auto finance = m_finance.eventFinance();
    const auto activity = m_activity.activity(QDateTime(today.addDays(-120), QTime(0, 0)), 5000);
    QVector<PersonPerformance> out;
    for (const auto &s : staff)
        if (s.active && (s.team == Team::Operations || s.team == Team::Sales))
            out << computePerformance(s, today, events, bookings, states, finance, activity);
    return out;
}

QVector<Activity> TeamService::recentActivity(int limit)
{
    m_session.require({Team::Operations, Team::Sales});
    return m_activity.activity(QDateTime::currentDateTime().addDays(-30), limit);
}

// ============================================================== AccessService
QVector<Staff> AccessService::staff()
{
    m_session.require({Team::Manager});
    return m_staff.allStaff();
}

int AccessService::createStaff(const Staff &s, const QString &password)
{
    m_session.require({Team::Manager});
    QStringList e;
    if (s.fullName.trimmed().isEmpty()) e << QStringLiteral("Type the full name.");
    if (s.login.trimmed().isEmpty()) e << QStringLiteral("Type a sign-in name.");
    if (s.team == Team::None) e << QStringLiteral("Pick a role.");
    if (password.size() < 8) e << QStringLiteral("Password must be at least 8 characters.");
    throwIfInvalid(e);
    return m_staff.createStaff(s, password);
}

void AccessService::changeTeam(int staffId, Team team)
{
    m_session.require({Team::Manager});
    if (staffId == m_session.staff().id)
        throw DomainError(QStringLiteral("You cannot change your own role."));
    m_staff.changeTeam(staffId, team);
}

void AccessService::setActive(int staffId, bool active)
{
    m_session.require({Team::Manager});
    if (staffId == m_session.staff().id)
        throw DomainError(QStringLiteral("You cannot switch off your own access."));
    m_staff.setActive(staffId, active);
}

void AccessService::resetPassword(int staffId, const QString &password)
{
    m_session.require({Team::Manager});
    if (password.size() < 8)
        throw DomainError(QStringLiteral("Password must be at least 8 characters."));
    m_staff.resetPassword(staffId, password);
}

void AccessService::resetPasswordFor(const QString &login, const QString &password)
{
    m_session.require({Team::Manager});
    const QString name = login.trimmed().toLower();
    for (const Staff &s : m_staff.allStaff()) {
        if (s.login == name) {
            resetPassword(s.id, password);
            return;
        }
    }
    throw DomainError(QStringLiteral("There is no account with the sign-in name \"%1\".").arg(name));
}

void AccessService::deleteStaff(int staffId)
{
    m_session.require({Team::Manager});
    if (staffId == m_session.staff().id)
        throw DomainError(QStringLiteral("You cannot delete your own account."));
    m_staff.deleteStaff(staffId);
}

void AccessService::changeMyPassword(const QString &password, const QString &confirm)
{
    m_session.require({Team::Operations, Team::Sales, Team::Manager});
    if (password.size() < 8)
        throw DomainError(QStringLiteral("The new password must be at least 8 characters."));
    if (password != confirm)
        throw DomainError(QStringLiteral("The two new passwords are not the same."));
    m_staff.changeOwnPassword(password);
}
