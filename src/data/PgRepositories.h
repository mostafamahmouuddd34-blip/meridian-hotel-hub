#pragma once
#include "data/Database.h"
#include "domain/Repositories.h"

// PostgreSQL implementation of every repository. Reads use plain SELECTs (filtered by the
// database's GRANTs and Row Level Security); writes call the SECURITY DEFINER functions.
class PgRepositories : public IStaffRepository,
                       public IEventRepository,
                       public IOptionRepository,
                       public IQuotationRepository,
                       public IBookingRepository,
                       public IFinanceRepository,
                       public IActivityRepository {
public:
    explicit PgRepositories(QString connectionName = Database::kConnectionName) : m_conn(std::move(connectionName)) {}

    // IStaffRepository
    Staff currentStaff() override;
    QVector<Staff> allStaff() override;
    int createStaff(const Staff &s, const QString &password) override;
    void changeTeam(int staffId, Team team) override;
    void setActive(int staffId, bool active) override;
    void resetPassword(int staffId, const QString &password) override;
    void changeOwnPassword(const QString &password) override;
    void deleteStaff(int staffId) override;

    // IEventRepository
    int sendEvent(const EventDraft &d) override;
    QVector<Event> events() override;
    Event event(int id) override;
    void cancelEvent(int id, const QString &reason) override;
    QStringList clientNames() override;

    // IOptionRepository
    QVector<HotelOption> optionsForEvent(int eventId) override;
    int addOption(const HotelOption &o) override;
    void updateOption(const HotelOption &o) override;
    void deleteOption(int optionId) override;
    int submitOptions(int eventId) override;
    int attachFile(int eventId, const QString &fileName, const QByteArray &content) override;
    QVector<AttachedFile> files(int eventId) override;
    QByteArray fileContent(int fileId) override;

    // IQuotationRepository
    int saveQuotation(int eventId, const QVector<QuoteLineInput> &lines, const QString &notes) override;
    QVector<Quotation> quotations(int eventId) override;
    void markSent(int quotationId) override;
    void confirmDeal(int quotationId) override;
    void replaceFailedBooking(int bookingId, int optionId, double markupPct) override;

    // IBookingRepository
    QVector<Booking> bookings() override;
    QVector<BookingState> bookingStates(int eventId) override;
    bool recordBooking(const BookingRecord &r) override;
    void markUnavailable(int bookingId, const QString &note) override;

    // IFinanceRepository
    QVector<EventFinance> eventFinance() override;
    QVector<Payment> payments() override;
    int recordPayment(const Payment &p) override;

    // IActivityRepository
    QVector<Activity> activity(const QDateTime &since, int limit) override;

private:
    QSqlQuery run(const QString &sql, Database::Binds binds = {});
    QVector<Event> loadEvents(const QString &where, Database::Binds binds);
    QString m_conn;
};
