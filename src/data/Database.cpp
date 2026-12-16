#include "data/Database.h"
#include "domain/Entities.h"
#include <QDate>
#include <QRegularExpression>
#include <QSqlError>
#include <QStringList>
#include <QVector>

namespace {
QString friendly(const QSqlError &err)
{
    QString text = err.databaseText().trimmed();
    if (text.isEmpty())
        text = err.text().trimmed();
    // PostgreSQL adds "ERROR:  ..." and trailing context lines
    text.remove(QStringLiteral("ERROR:  "));
    const int nl = text.indexOf(QLatin1Char('\n'));
    if (nl > 0)
        text = text.left(nl);
    text.remove(QRegularExpression(QStringLiteral("\\(\\w{5}\\)$")));
    const QString code = err.nativeErrorCode();
    if (code == QLatin1String("42501") && !text.contains(QLatin1String("Permission denied"), Qt::CaseInsensitive))
        text = QStringLiteral("Permission denied: your role cannot see or change this. (%1)").arg(text);
    return text.trimmed();
}
}

bool Database::driverAvailable() { return QSqlDatabase::isDriverAvailable(QStringLiteral("QPSQL")); }

void Database::open(const ConnectionSettings &s, const QString &name)
{
    if (!driverAvailable())
        throw DomainError(QStringLiteral("The PostgreSQL driver (qsqlpsql.dll / libpq.dll) is missing. Reinstall the app."));
    close(name);
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QPSQL"), name);
    db.setHostName(s.host);
    db.setPort(s.port);
    db.setDatabaseName(s.database);
    db.setUserName(s.user);
    db.setPassword(s.password);
    db.setConnectOptions(QStringLiteral("connect_timeout=5;application_name=SobihOperation"));
    if (!db.open()) {
        const QString raw = db.lastError().text();
        QString msg;
        if (raw.contains(QLatin1String("password authentication failed")) || raw.contains(QLatin1String("does not exist")))
            msg = QStringLiteral("Sign-in name or password is wrong.");
        else if (raw.contains(QLatin1String("not permitted to log in")))
            msg = QStringLiteral("Your access has been switched off. Ask the Manager.");
        else if (raw.contains(QLatin1String("Connection refused")) || raw.contains(QLatin1String("could not connect"))
                 || raw.contains(QLatin1String("timeout")) || raw.contains(QLatin1String("could not translate host name"))
                 || raw.contains(QLatin1String("Unknown host")) || raw.contains(QLatin1String("No route to host"))
                 || raw.contains(QLatin1String("Network is unreachable")))
            msg = (s.host == QLatin1String("localhost") || s.host == QLatin1String("127.0.0.1"))
                      ? QStringLiteral("Cannot reach the database server at %1:%2. Is it running?").arg(s.host).arg(s.port)
                      : QStringLiteral("Cannot reach the main Sobih Operation computer (%1). Make sure it is switched on and "
                                       "connected to the office network.").arg(s.host);
        else
            msg = raw;
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(name);
        throw DomainError(msg);
    }
    QSqlQuery q(db);
    q.exec(QStringLiteral("SET search_path = app, pg_temp"));
}

void Database::close(const QString &name)
{
    if (!QSqlDatabase::contains(name))
        return;
    {
        QSqlDatabase db = QSqlDatabase::database(name, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(name);
}

QSqlDatabase Database::connection(const QString &name) { return QSqlDatabase::database(name, false); }

QSqlQuery Database::exec(const QString &sql, Binds binds, const QString &name)
{
    QSqlDatabase db = connection(name);
    if (!db.isOpen())
        throw DomainError(QStringLiteral("Not connected to the database. Please sign in again."));
    QSqlQuery q(db);
    q.setForwardOnly(true);
    if (!q.prepare(sql))
        throw DomainError(friendly(q.lastError()));
    for (const auto &b : binds)
        q.bindValue(QString::fromLatin1(b.first), b.second);
    if (!q.exec())
        throw DomainError(friendly(q.lastError()));
    return q;
}

QVariant Database::nullDate() { return QVariant(QMetaType::fromType<QDate>()); }
QVariant Database::dateOrNull(const QDate &d) { return d.isValid() ? QVariant(d) : nullDate(); }
QVariant Database::intOrNull(int id) { return id > 0 ? QVariant(id) : QVariant(QMetaType::fromType<int>()); }

QString Database::intArray(const QVector<int> &v)
{
    QStringList parts;
    for (int i : v)
        parts << QString::number(i);
    return QLatin1Char('{') + parts.join(QLatin1Char(',')) + QLatin1Char('}');
}

QString Database::dateArray(const QVector<QDate> &v)
{
    QStringList parts;
    for (const QDate &d : v)
        parts << (d.isValid() ? d.toString(Qt::ISODate) : QStringLiteral("NULL"));
    return QLatin1Char('{') + parts.join(QLatin1Char(',')) + QLatin1Char('}');
}

QString Database::numericArray(const QVector<double> &v)
{
    QStringList parts;
    for (double d : v)
        parts << QString::number(d, 'f', 2);
    return QLatin1Char('{') + parts.join(QLatin1Char(',')) + QLatin1Char('}');
}
