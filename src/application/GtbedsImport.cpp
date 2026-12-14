#include "application/GtbedsImport.h"
#include <QHash>
#include <QRegularExpression>

QStringList GtbedsImport::splitCsvLine(const QString &line, QChar sep)
{
    QStringList out;
    QString cur;
    bool quoted = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (quoted) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                    cur += QLatin1Char('"');
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                cur += c;
            }
        } else if (c == QLatin1Char('"')) {
            quoted = true;
        } else if (c == sep) {
            out << cur.trimmed();
            cur.clear();
        } else {
            cur += c;
        }
    }
    out << cur.trimmed();
    return out;
}

namespace {
QString fieldFor(const QString &header)
{
    const QString h = header.toLower();
    if (h.contains(QLatin1String("cancel"))) return QStringLiteral("cancellation");
    if (h.contains(QLatin1String("hotel")) || h == QLatin1String("name")) return QStringLiteral("hotel");
    if (h.contains(QLatin1String("star")) || h.contains(QLatin1String("category"))) return QStringLiteral("stars");
    if (h.contains(QLatin1String("dist"))) return QStringLiteral("distance");
    if (h.contains(QLatin1String("board")) || h.contains(QLatin1String("meal"))) return QStringLiteral("board");
    if (h.contains(QLatin1String("net")) || h.contains(QLatin1String("rate")) || h.contains(QLatin1String("price")))
        return h.contains(QLatin1String("valid")) ? QStringLiteral("valid") : QStringLiteral("net");
    if (h.contains(QLatin1String("valid")) || h.contains(QLatin1String("expir"))) return QStringLiteral("valid");
    if (h.contains(QLatin1String("ref"))) return QStringLiteral("ref");
    if (h.contains(QLatin1String("avail")) || h == QLatin1String("rooms") || h.contains(QLatin1String("qty")))
        return QStringLiteral("rooms");
    if (h.contains(QLatin1String("room"))) return QStringLiteral("room");
    return {};
}

double toNumber(QString s)
{
    s.remove(QRegularExpression(QStringLiteral("[^0-9,.\\-]")));
    if (s.count(QLatin1Char(',')) == 1 && !s.contains(QLatin1Char('.')))
        s.replace(QLatin1Char(','), QLatin1Char('.'));
    else
        s.remove(QLatin1Char(','));
    return s.toDouble();
}

QDate toDate(const QString &s)
{
    for (const char *fmt : {"yyyy-MM-dd", "dd/MM/yyyy", "d/M/yyyy", "dd.MM.yyyy", "dd-MM-yyyy", "d MMM yyyy"}) {
        const QDate d = QDate::fromString(s.trimmed(), QString::fromLatin1(fmt));
        if (d.isValid())
            return d;
    }
    return {};
}

int toStars(const QString &s)
{
    // "4", "4*", "4 stars" -> the number; "****" or "★★★★" -> count the symbols
    const int n = static_cast<int>(toNumber(s));
    if (n > 0)
        return n;
    return s.count(QChar(0x2605)) + s.count(QLatin1Char('*'));
}
}

GtbedsImportResult GtbedsImport::parseCsv(const QString &text, int eventId)
{
    GtbedsImportResult result;
    QStringList lines = text.split(QRegularExpression(QStringLiteral("\r\n|\n|\r")), Qt::SkipEmptyParts);
    if (lines.isEmpty()) {
        result.warnings << QStringLiteral("The file has no rows.");
        return result;
    }
    const QString first = lines.first();
    QChar sep = QLatin1Char(',');
    if (first.count(QLatin1Char(';')) > first.count(sep)) sep = QLatin1Char(';');
    if (first.count(QLatin1Char('\t')) > first.count(sep)) sep = QLatin1Char('\t');

    static const QStringList defaultOrder{QStringLiteral("hotel"), QStringLiteral("stars"), QStringLiteral("distance"),
                                          QStringLiteral("room"), QStringLiteral("board"), QStringLiteral("net"),
                                          QStringLiteral("rooms"), QStringLiteral("valid"), QStringLiteral("ref"),
                                          QStringLiteral("cancellation")};
    QHash<QString, int> col;
    const QStringList head = splitCsvLine(first, sep);
    for (int i = 0; i < head.size(); ++i) {
        const QString f = fieldFor(head.at(i));
        if (!f.isEmpty() && !col.contains(f))
            col.insert(f, i);
    }
    // A real header names several known columns; a data row ("Hotel A,5,...") does not.
    const bool hasHeader = col.contains(QStringLiteral("hotel")) && col.size() >= 3;
    if (!hasHeader)
        col.clear();
    if (hasHeader) {
        lines.removeFirst();
    } else {
        for (int i = 0; i < defaultOrder.size(); ++i)
            col.insert(defaultOrder.at(i), i);
    }

    int rowNo = hasHeader ? 1 : 0;
    for (const QString &line : lines) {
        ++rowNo;
        const QStringList c = splitCsvLine(line, sep);
        auto get = [&](const QString &f) { const int i = col.value(f, -1); return (i >= 0 && i < c.size()) ? c.at(i) : QString(); };
        HotelOption o;
        o.eventId = eventId;
        o.hotel = get(QStringLiteral("hotel"));
        if (o.hotel.isEmpty())
            continue;
        o.stars = get(QStringLiteral("stars")).isEmpty() ? 4 : toStars(get(QStringLiteral("stars")));
        o.distanceKm = toNumber(get(QStringLiteral("distance")));
        o.roomType = get(QStringLiteral("room"));
        const QString board = get(QStringLiteral("board")).toUpper();
        o.board = board.isEmpty() ? QStringLiteral("BB") : board.left(2);
        o.netRate = toNumber(get(QStringLiteral("net")));
        o.roomsAvailable = static_cast<int>(toNumber(get(QStringLiteral("rooms"))));
        o.validUntil = toDate(get(QStringLiteral("valid")));
        o.gtbedsRef = get(QStringLiteral("ref"));
        o.cancellation = get(QStringLiteral("cancellation"));
        const QStringList problems = o.validate();
        if (!problems.isEmpty())
            result.warnings << QStringLiteral("Row %1 (%2): %3").arg(rowNo).arg(o.hotel, problems.join(QLatin1Char(' ')));
        result.options << o;
    }
    if (result.options.isEmpty())
        result.warnings << QStringLiteral("No hotel rows were found.");
    return result;
}
