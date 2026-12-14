#pragma once
#include "domain/Entities.h"

// Quotation maths. Must match the database (round(net * (1 + markup/100), 2)).
namespace Pricing {
double round2(double v);
double clientRate(double netRate, double markupPct);
double lineSell(double clientRate, int rooms, int nights);
double lineCost(double netRate, int rooms, int nights);

struct Totals {
    int rooms = 0;
    double sell = 0;
    double cost = 0;
    double profit() const { return sell - cost; }
    double marginPct() const { return sell > 0 ? profit() / sell * 100.0 : 0.0; }
};
Totals totals(const QVector<QuotationLine> &lines, int nights);
}
