#pragma once
#include <QColor>
#include <QDate>
#include <QString>

class QApplication;

namespace Theme {
inline const QColor Night{0x0F, 0x22, 0x36};
inline const QColor Panel{0x1C, 0x33, 0x50};
inline const QColor Ground{0xEE, 0xF2, 0xF6};
inline const QColor Line{0xD9, 0xE0, 0xE8};
inline const QColor Muted{0x4A, 0x5A, 0x6E};
inline const QColor Brass{0x9C, 0x6F, 0x12};
inline const QColor BrassLight{0xD9, 0xB4, 0x5A};
inline const QColor Coral{0xD6, 0x45, 0x3D};
inline const QColor Amber{0xC9, 0x9A, 0x2E};
inline const QColor Green{0x0F, 0x7B, 0x55};
inline const QColor RedText{0xB3, 0x26, 0x1E};

void apply(QApplication &app);   // bundled font + Qt Style Sheet

QString money(double amount, int decimals = 0);   // "€1,234"
QString percent(double pct);                       // "18.0%"
QString date(const QDate &d);                      // "14 Dec 2026"
QString shortDate(const QDate &d);                 // "14 Dec"
QString stars(int n);                              // "★★★★"
}
