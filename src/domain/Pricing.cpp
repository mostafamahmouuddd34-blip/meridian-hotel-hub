#include "domain/Pricing.h"
#include <cmath>

double Pricing::round2(double v) { return std::round(v * 100.0) / 100.0; }

double Pricing::clientRate(double netRate, double markupPct) { return round2(netRate * (1.0 + markupPct / 100.0)); }

double Pricing::lineSell(double clientRate, int rooms, int nights) { return round2(clientRate * rooms * nights); }

double Pricing::lineCost(double netRate, int rooms, int nights) { return round2(netRate * rooms * nights); }

Pricing::Totals Pricing::totals(const QVector<QuotationLine> &lines, int nights)
{
    Totals t;
    for (const auto &l : lines) {
        const int n = l.nights() > 0 ? l.nights() : nights;   // a hotel may be taken for only part of the event
        t.rooms += l.rooms;
        t.sell += lineSell(l.clientRate, l.rooms, n);
        t.cost += lineCost(l.netRate, l.rooms, n);
    }
    t.sell = round2(t.sell);
    t.cost = round2(t.cost);
    return t;
}
