#pragma once
#include "domain/Entities.h"

// Reads hotel options from a GTBeds export saved as CSV (comma, semicolon or tab separated).
// The first row may be a header; recognised columns (any order, case-insensitive):
//   hotel, stars, distance, room, board, net, rooms, valid, ref, cancellation
// Without a header, columns are read in that order.
struct GtbedsImportResult {
    QVector<HotelOption> options;
    QStringList warnings;
};

namespace GtbedsImport {
GtbedsImportResult parseCsv(const QString &text, int eventId);
QStringList splitCsvLine(const QString &line, QChar sep);
}
