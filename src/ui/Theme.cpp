#include "ui/Theme.h"
#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QLocale>

namespace {
const QLocale kEn(QLocale::English, QLocale::UnitedKingdom);
}

void Theme::apply(QApplication &app)
{
    const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/SchibstedGrotesk.ttf"));
    QString family = QStringLiteral("Segoe UI");
    if (id >= 0 && !QFontDatabase::applicationFontFamilies(id).isEmpty())
        family = QFontDatabase::applicationFontFamilies(id).first();
    QFont f(family, 11);
    // Fallbacks for glyphs the brand font lacks (e.g. the star in hotel ratings)
    f.setFamilies({family, QStringLiteral("Segoe UI"), QStringLiteral("Segoe UI Symbol")});
    f.setStyleStrategy(QFont::PreferAntialias);
    app.setFont(f);

    QFile qss(QStringLiteral(":/theme.qss"));
    if (qss.open(QIODevice::ReadOnly)) {
        QString css = QString::fromUtf8(qss.readAll());
        css.replace(QStringLiteral("\"Schibsted Grotesk\""),
                    QLatin1Char('"') + family + QStringLiteral("\", \"Segoe UI\", \"Segoe UI Symbol\""));
        app.setStyleSheet(css);
    }
}

QString Theme::money(double amount, int decimals)
{
    const QString n = kEn.toString(qAbs(amount), 'f', decimals);
    return (amount < 0 ? QStringLiteral("-€") : QStringLiteral("€")) + n;
}

QString Theme::percent(double pct) { return kEn.toString(pct, 'f', 1) + QLatin1Char('%'); }

QString Theme::date(const QDate &d) { return d.isValid() ? kEn.toString(d, QStringLiteral("d MMM yyyy")) : QStringLiteral("—"); }

QString Theme::shortDate(const QDate &d) { return d.isValid() ? kEn.toString(d, QStringLiteral("d MMM")) : QStringLiteral("—"); }

QString Theme::stars(int n) { return QString(qBound(0, n, 5), QChar(0x2605)); }
