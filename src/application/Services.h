#pragma once
// Use cases. Views call these, never SQL. Each method checks the caller's role first.
#include "application/Session.h"
#include "domain/Pricing.h"
#include "domain/Repositories.h"

struct TodoItem {
    QString title;
    QString detail;
    QString action;      // button text, e.g. "Add options"
    Page target = Page::OpsDashboard;
    int eventId = 0;
    int bookingId = 0;
    bool urgent = false; // coral dot; otherwise amber
    QDate due;
};

class EventService {
public:
    EventService(const Session &s, IEventRepository &events, IStaffRepository &staff)
        : m_session(s), m_events(events), m_staff(staff) {}
    int sendEvent(const EventDraft &draft);                 // Manager only
    void cancelEvent(int eventId, const QString &reason);   // Manager only
    QVector<Event> events();
    Event event(int id);
    QStringList clientNames();
    QVector<Staff> staffInTeam(Team team);                  // for assignee pickers
private:
    const Session &m_session;
    IEventRepository &m_events;
    IStaffRepository &m_staff;
};

class OptionService {
public:
    OptionService(const Session &s, IEventRepository &events, IOptionRepository &options, IBookingRepository &bookings)
        : m_session(s), m_events(events), m_options(options), m_bookings(bookings) {}
    QVector<Event> eventsNeedingOptions();   // not cancelled, not fully booked
    QVector<HotelOption> options(int eventId);
    int addOption(const HotelOption &o);
    void updateOption(const HotelOption &o);
    void removeOption(int optionId);
    int submitToSales(int eventId);
    int attachFile(int eventId, const QString &fileName, const QByteArray &content);
    QVector<AttachedFile> files(int eventId);
    QByteArray fileContent(int fileId);
    QVector<TodoItem> todo(const QDate &today);
private:
    const Session &m_session;
    IEventRepository &m_events;
    IOptionRepository &m_options;
    IBookingRepository &m_bookings;
};

class QuotationService {
public:
    QuotationService(const Session &s, IEventRepository &events, IOptionRepository &options,
                     IQuotationRepository &quotes, IBookingRepository &bookings)
        : m_session(s), m_events(events), m_options(options), m_quotes(quotes), m_bookings(bookings) {}
    QVector<Event> eventsWithOptions();            // Sales only sees submitted events
    QVector<HotelOption> submittedOptions(int eventId);
    // Preview lines (client rate computed) before saving
    QVector<QuotationLine> previewLines(int eventId, const QVector<QuoteLineInput> &inputs);
    int saveQuotation(int eventId, const QVector<QuoteLineInput> &lines, const QString &notes);
    QVector<Quotation> quotations(int eventId);
    Quotation currentQuotation(int eventId);       // latest non-superseded, id 0 if none
    void markSent(int quotationId);
    void confirmDeal(int quotationId);
    QVector<BookingState> bookingStates(int eventId);
    void offerAlternative(int bookingId, int optionId, double markupPct);
    QVector<TodoItem> todo(const QDate &today);
private:
    const Session &m_session;
    IEventRepository &m_events;
    IOptionRepository &m_options;
    IQuotationRepository &m_quotes;
    IBookingRepository &m_bookings;
};

class BookingService {
public:
    BookingService(const Session &s, IBookingRepository &bookings) : m_session(s), m_bookings(bookings) {}
    QVector<Booking> bookings();
    bool recordBooking(const BookingRecord &r);   // true = cost above quote (alert)
    void markUnavailable(int bookingId, const QString &note);
private:
    const Session &m_session;
    IBookingRepository &m_bookings;
};

struct FinanceTotals {
    double clientsOwe = 0;
    double owedToGtbeds = 0;
    double revenue = 0;
    double cost = 0;
    double profit() const { return revenue - cost; }
    double marginPct() const { return revenue > 0 ? profit() / revenue * 100.0 : 0.0; }
};

class FinanceService {
public:
    FinanceService(const Session &s, IFinanceRepository &finance, IBookingRepository &bookings)
        : m_session(s), m_finance(finance), m_bookings(bookings) {}
    QVector<EventFinance> eventFinance();
    FinanceTotals totals(const QVector<EventFinance> &rows) const;
    QVector<Payment> payments();
    int recordPayment(const Payment &p);
    QVector<Booking> costAlerts();   // booked above the quoted net
private:
    const Session &m_session;
    IFinanceRepository &m_finance;
    IBookingRepository &m_bookings;
};

class TeamService {
public:
    TeamService(const Session &s, IStaffRepository &staff, IEventRepository &events, IQuotationRepository &quotes,
                IBookingRepository &bookings, IFinanceRepository &finance, IActivityRepository &activity)
        : m_session(s), m_staff(staff), m_events(events), m_quotes(quotes), m_bookings(bookings),
          m_finance(finance), m_activity(activity) {}
    QVector<PersonPerformance> performance(const QDate &today);
    QVector<Activity> recentActivity(int limit);   // any signed-in role (summaries carry no prices)
private:
    const Session &m_session;
    IStaffRepository &m_staff;
    IEventRepository &m_events;
    IQuotationRepository &m_quotes;
    IBookingRepository &m_bookings;
    IFinanceRepository &m_finance;
    IActivityRepository &m_activity;
};

class AccessService {
public:
    AccessService(const Session &s, IStaffRepository &staff) : m_session(s), m_staff(staff) {}
    QVector<Staff> staff();
    int createStaff(const Staff &s, const QString &password);
    void changeTeam(int staffId, Team team);
    void setActive(int staffId, bool active);
    void resetPassword(int staffId, const QString &password);
    // Manager resets the password of the person with this sign-in name ("Forgot password?").
    void resetPasswordFor(const QString &login, const QString &password);
    // Manager deletes someone's account (not their own). Their past work stays in the records.
    void deleteStaff(int staffId);
    // Any signed-in person changes their own password.
    void changeMyPassword(const QString &password, const QString &confirm);
private:
    const Session &m_session;
    IStaffRepository &m_staff;
};

// Computes one person's performance from raw data. Pure function, unit tested.
PersonPerformance computePerformance(const Staff &person, const QDate &today, const QVector<Event> &events,
                                     const QVector<Booking> &bookings, const QVector<BookingState> &states,
                                     const QVector<EventFinance> &finance, const QVector<Activity> &activity);
