#pragma once
// Domain entities: plain data, no SQL and no UI.
#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>
#include <stdexcept>

enum class Team { None, Operations, Sales, Manager };

QString teamKey(Team t);            // "operations" / "sales" / "manager"
QString teamDisplayName(Team t);    // "Operations" / "Sales" / "Manager"
Team teamFromKey(const QString &key);

// Thrown by repositories and services; the message is safe to show to staff.
class DomainError : public std::runtime_error {
public:
    explicit DomainError(const QString &message) : std::runtime_error(message.toStdString()) {}
    QString message() const { return QString::fromStdString(what()); }
};

struct Staff {
    int id = 0;
    QString login;
    QString fullName;
    QString email;
    Team team = Team::None;
    bool active = true;
};

namespace EventStatus {
inline const QString Sent = QStringLiteral("sent");
inline const QString OptionsSubmitted = QStringLiteral("options_submitted");
inline const QString Quoted = QStringLiteral("quoted");
inline const QString DealConfirmed = QStringLiteral("deal_confirmed");
inline const QString Booked = QStringLiteral("booked");
inline const QString Cancelled = QStringLiteral("cancelled");
QString label(const QString &status);
}

struct EventDraft {
    QString client;
    QString name;
    QString city;
    QString venue;
    QDate checkIn;
    QDate checkOut;
    int rooms = 0;
    QString roomType = QStringLiteral("Single");
    int stars = 4;
    double budgetPerNight = 0;
    double maxDistanceKm = 5;
    QDate optionsDue;
    QString notes;
    int opsAssignee = 0;    // 0 = anyone in the team
    int salesAssignee = 0;
    QStringList validate() const;   // empty = valid
};

struct Event {
    int id = 0;
    QString clientName;
    QString name;
    QString city;
    QString venue;
    QDate checkIn;
    QDate checkOut;
    int rooms = 0;
    QString roomType;
    int stars = 4;
    double budgetPerNight = 0;
    double maxDistanceKm = 0;
    QDate optionsDue;
    QString notes;
    QString status;
    int opsAssignee = 0;
    int salesAssignee = 0;
    QDateTime createdAt;
    QDateTime submittedAt;
    QDateTime confirmedAt;
    int submittedBy = 0;
    int submittedOptions = 0;   // count visible to the caller
    int draftOptions = 0;       // Operations / Manager only
    int nights() const { return checkIn.daysTo(checkOut); }
    QString summaryLine() const;   // "CityCube Berlin, 7 to 10 Jun 2027. 25 rooms, 4* Single, up to 150 a night"
};

struct HotelOption {
    int id = 0;
    int eventId = 0;
    QString hotel;
    int stars = 4;
    double distanceKm = 0;
    QString roomType;
    QString board = QStringLiteral("BB");   // RO / BB / HB / FB
    double netRate = 0;
    int roomsAvailable = 0;
    QDate validUntil;
    QString gtbedsRef;
    QString cancellation;
    bool submitted = false;
    QStringList validate() const;
};

struct AttachedFile {
    int id = 0;
    int eventId = 0;
    QString fileName;
    int sizeBytes = 0;
    QDateTime uploadedAt;
};

struct QuoteLineInput {
    int optionId = 0;
    int rooms = 0;
    double markupPct = 0;
    QDate checkIn;    // empty = the event's dates
    QDate checkOut;
};

struct QuotationLine {
    int id = 0;
    int optionId = 0;
    QString hotel;
    QString roomType;
    QString board;
    int stars = 0;
    int rooms = 0;
    double markupPct = 0;
    double netRate = 0;
    double clientRate = 0;
    QDate checkIn;    // this hotel's own dates (may be part of the event)
    QDate checkOut;
    int nights() const { return checkIn.isValid() && checkOut.isValid() ? checkIn.daysTo(checkOut) : 0; }
};

struct Quotation {
    int id = 0;
    int eventId = 0;
    QString status;   // draft / sent / accepted / superseded
    QString notes;
    QDateTime createdAt;
    QDateTime sentAt;
    QDateTime acceptedAt;
    QVector<QuotationLine> lines;
};

struct Booking {
    int id = 0;
    int eventId = 0;
    QString eventName;
    QString clientName;
    QDate checkIn;
    QDate checkOut;
    QString hotel;
    QString roomType;
    int rooms = 0;
    double quotedNet = 0;
    QString status;   // to_book / confirmed / failed / cancelled
    QString gtbedsRef;
    QString hotelConfirmation;
    double bookedNet = -1;   // -1 = not booked yet
    QDate freeCancelUntil;
    QDate gtbedsPayBy;
    QString guestNames;
    QString note;
    bool eventCancelled = false;
    int nights() const { return checkIn.daysTo(checkOut); }
    bool costAboveQuote() const { return bookedNet >= 0 && bookedNet > quotedNet + 0.004; }
    // Alert only for live events: a cancelled event's booking is no longer a cost to watch.
    bool needsCostAlert() const { return status == QLatin1String("confirmed") && !eventCancelled && costAboveQuote(); }
};

// What Sales may see about a booking: never costs.
struct BookingState {
    int id = 0;
    int eventId = 0;
    int optionId = 0;
    QString hotel;
    QString roomType;
    int rooms = 0;
    QString status;
    QString note;
};

struct BookingRecord {
    int bookingId = 0;
    QString gtbedsRef;
    QString hotelConfirmation;
    double bookedNet = 0;
    int rooms = 0;
    QDate freeCancelUntil;
    QDate gtbedsPayBy;
    QString guestNames;
};

struct Payment {
    int id = 0;
    QString direction;   // from_client / to_gtbeds
    int eventId = 0;
    QString eventName;
    int bookingId = 0;
    double amount = 0;
    QDate paidOn;
    QString method;
    QString reference;
};

struct EventFinance {
    int eventId = 0;
    QString eventName;
    QString clientName;
    QString status;
    QDate checkIn;
    double revenue = 0;          // accepted quotation total (client side)
    double cost = 0;             // GTBeds cost (booked net, else quoted net)
    double receivedFromClient = 0;
    double paidToGtbeds = 0;
    QDate clientDueDate;
    QDate gtbedsPayBy;           // earliest unpaid pay-by date
    double profit() const { return revenue - cost; }
    double marginPct() const { return revenue > 0 ? profit() / revenue * 100.0 : 0.0; }
    double clientOwes() const { return revenue - receivedFromClient; }
    double owedToGtbeds() const { return cost - paidToGtbeds; }
};

struct Activity {
    QDateTime at;
    int staffId = 0;
    QString staffName;
    QString team;
    QString kind;
    int eventId = 0;
    QString summary;
    bool isTask = false;
};

struct PendingTask {
    QString title;
    QString detail;
    QDate due;
    bool overdue = false;
};

struct PersonPerformance {
    Staff staff;
    QVector<Activity> today;
    QVector<PendingTask> pending;
    int completedTotal = 0;
    int completedLast7[7] = {0, 0, 0, 0, 0, 0, 0};   // index 6 = today
    // Operations
    int optionsSubmitted = 0;
    int bookingsRecorded = 0;
    double avgHoursToSubmit = 0;
    double onTimePct = 0;
    // Sales
    int quotesSent = 0;
    int dealsConfirmed = 0;
    double winRatePct = 0;
    double valueWon = 0;
    int score = 0;
};
