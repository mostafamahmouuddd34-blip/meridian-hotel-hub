#pragma once
#include <QDate>
#include <QDate>
#include <QSqlDatabase>
#include <QVector>
#include <QSqlQuery>
#include <QString>
#include <QVariant>
#include <initializer_list>
#include <utility>

struct ConnectionSettings {
    QString host = QStringLiteral("localhost");
    int port = 5432;
    QString database = QStringLiteral("meridian");
    QString user;
    QString password;
};

// One PostgreSQL connection per signed-in employee (their own credentials).
namespace Database {
inline const QString kConnectionName = QStringLiteral("meridian");

// Opens the connection; throws DomainError with a friendly message on failure.
void open(const ConnectionSettings &settings, const QString &connectionName = kConnectionName);
void close(const QString &connectionName = kConnectionName);
QSqlDatabase connection(const QString &connectionName = kConnectionName);
bool driverAvailable();

using Binds = std::initializer_list<std::pair<const char *, QVariant>>;
// Runs SQL with named binds (":name"); throws DomainError with the database's message.
QSqlQuery exec(const QString &sql, Binds binds = {}, const QString &connectionName = kConnectionName);

QVariant nullDate();
QVariant dateOrNull(const QDate &d);
QVariant intOrNull(int id);   // 0 -> NULL
QString intArray(const QVector<int> &v);      // "{1,2,3}" for ::int[] casts
QString numericArray(const QVector<double> &v);
QString dateArray(const QVector<QDate> &v);    // "{2027-01-13,NULL}"; an invalid date becomes NULL
}
