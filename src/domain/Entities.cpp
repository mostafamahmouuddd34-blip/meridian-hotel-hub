#include "domain/Entities.h"
#include <QLocale>

QString teamKey(Team t)
{
    switch (t) {
    case Team::Operations: return QStringLiteral("operations");
    case Team::Sales: return QStringLiteral("sales");
    case Team::Manager: return QStringLiteral("manager");
    case Team::None: break;
    }
    return {};
}

QString teamDisplayName(Team t)
{
    switch (t) {
    case Team::Operations: return QStringLiteral("Operations");
    case Team::Sales: return QStringLiteral("Sales");
    case Team::Manager: return QStringLiteral("Manager");
    case Team::None: break;
    }
    return QStringLiteral("No team");
}

Team teamFromKey(const QString &key)
{
    if (key == QLatin1String("operations")) return Team::Operations;
    if (key == QLatin1String("sales")) return Team::Sales;
    if (key == QLatin1String("manager")) return Team::Manager;
    return Team::None;
}

QString EventStatus::label(const QString &status)
{
    if (status == Sent) return QStringLiteral("New, waiting for options");
    if (status == OptionsSubmitted) return QStringLiteral("Options submitted");
    if (status == Quoted) return QStringLiteral("Quoted");
    if (status == DealConfirmed) return QStringLiteral("Deal confirmed");
    if (status == Booked) return QStringLiteral("Booked");
    if (status == Cancelled) return QStringLiteral("Cancelled");
    return status;
}

QStringList EventDraft::validate() const
{
    QStringList e;
    if (client.trimmed().isEmpty()) e << QStringLiteral("Type the client.");
    if (name.trimmed().isEmpty()) e << QStringLiteral("Type the event name.");
    if (city.trimmed().isEmpty()) e << QStringLiteral("Type the city.");
    if (!checkIn.isValid() || !checkOut.isValid() || checkOut <= checkIn)
        e << QStringLiteral("Check-out must be after check-in.");
    if (rooms <= 0) e << QStringLiteral("Rooms needed must be more than zero.");
    if (stars < 1 || stars > 5) e << QStringLiteral("Star rating must be 1 to 5.");
    if (budgetPerNight < 0) e << QStringLiteral("Budget cannot be negative.");
    if (!optionsDue.isValid()) e << QStringLiteral("Pick the date options are needed by.");
    else if (checkIn.isValid() && optionsDue > checkIn)
        e << QStringLiteral("Options must be due before check-in.");
    return e;
}

QString Event::summaryLine() const
{
    const QLocale en(QLocale::English);
    return QStringLiteral("%1, %2 to %3. %4 rooms, %5★ %6, up to %7 a night")
        .arg(venue.isEmpty() ? city : venue + QStringLiteral(", ") + city,
             en.toString(checkIn, QStringLiteral("d MMM")),
             en.toString(checkOut, QStringLiteral("d MMM yyyy")))
        .arg(rooms)
        .arg(stars)
        .arg(roomType)
        .arg(en.toString(budgetPerNight, 'f', 0));
}

QStringList HotelOption::validate() const
{
    QStringList e;
    if (hotel.trimmed().isEmpty()) e << QStringLiteral("Type the hotel name.");
    if (stars < 1 || stars > 5) e << QStringLiteral("Stars must be 1 to 5.");
    if (netRate <= 0) e << QStringLiteral("Net rate must be more than zero.");
    if (roomsAvailable < 0) e << QStringLiteral("Rooms cannot be negative.");
    if (distanceKm < 0) e << QStringLiteral("Distance cannot be negative.");
    static const QStringList boards{QStringLiteral("RO"), QStringLiteral("BB"), QStringLiteral("HB"), QStringLiteral("FB")};
    if (!boards.contains(board)) e << QStringLiteral("Board must be RO, BB, HB or FB.");
    return e;
}
