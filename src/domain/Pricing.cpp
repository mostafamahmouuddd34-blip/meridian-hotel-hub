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
        t.rooms += l.rooms;
        t.sell += lineSell(l.clientRate, l.rooms, nights);
        t.cost += lineCost(l.netRate, l.rooms, nights);
    }
    t.sell = round2(t.sell);
    t.cost = round2(t.cost);
    return t;
}
