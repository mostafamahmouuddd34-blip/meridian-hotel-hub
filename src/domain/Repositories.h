#pragma once
// Repository interfaces. The data layer implements them with PostgreSQL;
// tests can implement them in memory. Errors are thrown as DomainError.
#include "domain/Entities.h"
#include <QByteArray>

class IStaffRepository {
public:
    virtual ~IStaffRepository() = default;
    virtual Staff currentStaff() = 0;     // the signed-in employee (team from PostgreSQL group roles)
    virtual QVector<Staff> allStaff() = 0;
    virtual int createStaff(const Staff &s, const QString &password) = 0;
    virtual void changeTeam(int staffId, Team team) = 0;
    virtual void setActive(int staffId, bool active) = 0;
    virtual void resetPassword(int staffId, const QString &password) = 0;
    virtual void changeOwnPassword(const QString &password) = 0;   // the signed-in person's own password
    virtual void deleteStaff(int staffId) = 0;   // removes the login; past work keeps the name
};

class IEventRepository {
public:
    virtual ~IEventRepository() = default;
    virtual int sendEvent(const EventDraft &draft) = 0;
    virtual QVector<Event> events() = 0;          // what the caller may see (Row Level Security)
    virtual Event event(int id) = 0;
    virtual void cancelEvent(int id, const QString &reason) = 0;
    virtual QStringList clientNames() = 0;
};

class IOptionRepository {
public:
    virtual ~IOptionRepository() = default;
    virtual QVector<HotelOption> optionsForEvent(int eventId) = 0;
    virtual int addOption(const HotelOption &o) = 0;
    virtual void updateOption(const HotelOption &o) = 0;
    virtual void deleteOption(int optionId) = 0;
    virtual int submitOptions(int eventId) = 0;
    virtual int attachFile(int eventId, const QString &fileName, const QByteArray &content) = 0;
    virtual QVector<AttachedFile> files(int eventId) = 0;
    virtual QByteArray fileContent(int fileId) = 0;
};

class IQuotationRepository {
public:
    virtual ~IQuotationRepository() = default;
    virtual int saveQuotation(int eventId, const QVector<QuoteLineInput> &lines, const QString &notes) = 0;
    virtual QVector<Quotation> quotations(int eventId = 0) = 0;   // 0 = all events
    virtual void markSent(int quotationId) = 0;
    virtual void confirmDeal(int quotationId) = 0;
    virtual void replaceFailedBooking(int bookingId, int optionId, double markupPct) = 0;
};

class IBookingRepository {
public:
    virtual ~IBookingRepository() = default;
    virtual QVector<Booking> bookings() = 0;                      // Operations / Manager
    virtual QVector<BookingState> bookingStates(int eventId) = 0; // Sales-safe view, 0 = all
    virtual bool recordBooking(const BookingRecord &r) = 0;       // true = cost above quoted net
    virtual void markUnavailable(int bookingId, const QString &note) = 0;
};

class IFinanceRepository {
public:
    virtual ~IFinanceRepository() = default;
    virtual QVector<EventFinance> eventFinance() = 0;
    virtual QVector<Payment> payments() = 0;
    virtual int recordPayment(const Payment &p) = 0;
};

class IActivityRepository {
public:
    virtual ~IActivityRepository() = default;
    virtual QVector<Activity> activity(const QDateTime &since, int limit) = 0;
};
