// Integration tests against the local "meridian_test" database (created by scripts/setup-db.ps1).
// They sign in as each sample employee and check that PostgreSQL itself enforces the role rules,
// then run the whole workflow: Manager -> Operations -> Sales -> Operations -> Manager.
#include "data/Database.h"
#include "data/PgRepositories.h"
#include "domain/Entities.h"
#include <QSettings>
#include <QSqlError>
#include <QtTest>

namespace {
QSettings &creds()
{
    static QSettings s(QStringLiteral(MERIDIAN_DEV_CREDENTIALS), QSettings::IniFormat);
    return s;
}

QString openAs(const QString &login)
{
    ConnectionSettings c;
    c.host = creds().value(QStringLiteral("database/host"), QStringLiteral("localhost")).toString();
    c.port = creds().value(QStringLiteral("database/port"), 5432).toInt();
    c.database = QStringLiteral("meridian_test");
    c.user = login;
    c.password = creds().value(QStringLiteral("staff/") + login).toString();
    Database::open(c, login);
    return login;
}

// Runs SQL as a user; returns the error text ("" on success) and the first value.
QString tryExec(const QString &conn, const QString &sql, QVariant *first = nullptr)
{
    try {
        auto q = Database::exec(sql, {}, conn);
        if (first && q.next())
            *first = q.value(0);
        return {};
    } catch (const DomainError &e) {
        return e.message().isEmpty() ? QStringLiteral("error") : e.message();
    }
}

int scalar(const QString &conn, const QString &sql)
{
    QVariant v;
    const QString err = tryExec(conn, sql, &v);
    if (!err.isEmpty())
        qFatal("SQL failed for %s: %s\n%s", qPrintable(conn), qPrintable(sql), qPrintable(err));
    return v.toInt();
}
}

class DbSecurityTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        if (!QFile::exists(QStringLiteral(MERIDIAN_DEV_CREDENTIALS)))
            QSKIP("No dev credentials: run scripts/setup-db.ps1 first.");
        QVERIFY(Database::driverAvailable());
        for (const char *u : {"mustafa", "nour", "salma"}) {
            try {
                openAs(QString::fromLatin1(u));
            } catch (const DomainError &e) {
                QSKIP(qPrintable(QStringLiteral("Database not reachable: ") + e.message()));
            }
        }
    }
    void cleanupTestCase()
    {
        for (const char *u : {"mustafa", "nour", "salma"})
            Database::close(QString::fromLatin1(u));
    }

    void teamsResolveFromGroupRoles()
    {
        QCOMPARE(PgRepositories(QStringLiteral("mustafa")).currentStaff().team, Team::Manager);
        QCOMPARE(PgRepositories(QStringLiteral("nour")).currentStaff().team, Team::Operations);
        QCOMPARE(PgRepositories(QStringLiteral("salma")).currentStaff().team, Team::Sales);
    }

    void salesOnlySeesSubmittedEvents()
    {
        // Event 1 (Digital Health Berlin) has not been submitted yet
        QCOMPARE(scalar(QStringLiteral("salma"), QStringLiteral("SELECT count(*) FROM app.events WHERE id = 1")), 0);
        QCOMPARE(scalar(QStringLiteral("nour"), QStringLiteral("SELECT count(*) FROM app.events WHERE id = 1")), 1);
        QCOMPARE(scalar(QStringLiteral("salma"), QStringLiteral("SELECT count(*) FROM app.hotel_options WHERE NOT submitted")), 0);
        QVERIFY(scalar(QStringLiteral("nour"), QStringLiteral("SELECT count(*) FROM app.hotel_options WHERE NOT submitted")) > 0);
    }

    void operationsNeverSeesSellingPricesOrMoney()
    {
        for (const char *t : {"quotations", "quotation_lines", "invoices", "payments"})
            QVERIFY2(!tryExec(QStringLiteral("nour"), QStringLiteral("SELECT * FROM app.%1").arg(QString::fromLatin1(t))).isEmpty(), t);
    }

    void salesNeverSeesGtbedsCostsOrPayments()
    {
        for (const char *t : {"bookings", "payments", "invoices", "option_files"})
            QVERIFY2(!tryExec(QStringLiteral("salma"), QStringLiteral("SELECT * FROM app.%1").arg(QString::fromLatin1(t))).isEmpty(), t);
        // the cost-free view works
        QVERIFY(tryExec(QStringLiteral("salma"), QStringLiteral("SELECT hotel_name, status FROM app.v_booking_status")).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("salma"), QStringLiteral("SELECT booked_net FROM app.v_booking_status")).isEmpty());
    }

    void nobodyWritesTablesDirectly()
    {
        QVERIFY(!tryExec(QStringLiteral("mustafa"), QStringLiteral("UPDATE app.events SET status = 'booked'")).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("nour"), QStringLiteral("INSERT INTO app.activity_log(team, kind, summary) VALUES ('x','x','x')")).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("salma"), QStringLiteral("DELETE FROM app.hotel_options")).isEmpty());
    }

    void onlyManagerSendsEvents()
    {
        const QString call = QStringLiteral("SELECT app.send_event('X', 'Y', 'Z', '', current_date + 10, current_date + 12, 5, "
                                            "'Single', 4, 100, 3, current_date + 2, '', NULL, NULL)");
        QVERIFY(!tryExec(QStringLiteral("nour"), call).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("salma"), call).isEmpty());
    }

    void wrongTeamCannotCallFunctions()
    {
        QVERIFY(!tryExec(QStringLiteral("salma"), QStringLiteral("SELECT app.submit_options(1)")).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("nour"), QStringLiteral("SELECT app.confirm_deal(4)")).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("nour"), QStringLiteral("SELECT app.record_payment('from_client', 5, NULL, 1, NULL, '', '')")).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("salma"), QStringLiteral("SELECT app.record_booking(1, 'R', '', 1, 1, NULL, NULL, '')")).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("nour"), QStringLiteral("SELECT app.create_staff('zz_hacker', 'H', '', 'manager', 'password123')")).isEmpty());
    }

    void deleteStaff()
    {
        PgRepositories mgr(QStringLiteral("mustafa"));
        const QString login = QStringLiteral("del%1").arg(QDateTime::currentMSecsSinceEpoch() % 10000000);
        Staff s;
        s.login = login;
        s.fullName = QStringLiteral("Temporary Person");
        s.team = Team::Sales;
        const int id = mgr.createStaff(s, QStringLiteral("temp-password-1"));

        // only a Manager may delete, and not themselves
        QVERIFY(!tryExec(QStringLiteral("nour"), QStringLiteral("SELECT app.delete_staff(%1)").arg(id)).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("salma"), QStringLiteral("SELECT app.delete_staff(%1)").arg(id)).isEmpty());
        QVERIFY(!tryExec(QStringLiteral("mustafa"), QStringLiteral("SELECT app.delete_staff(app.me())")).isEmpty());

        mgr.deleteStaff(id);
        bool listed = false;
        for (const Staff &x : mgr.allStaff())
            listed |= x.id == id;
        QVERIFY(!listed);                                     // gone from the lists
        QCOMPARE(scalar(QStringLiteral("mustafa"), QStringLiteral("SELECT count(*) FROM pg_roles WHERE rolname = '%1'").arg(login)), 0);   // login removed
        QVERIFY_THROWS_EXCEPTION(DomainError, mgr.deleteStaff(id));   // already deleted

        // the sign-in name can be used again
        const int again = mgr.createStaff(s, QStringLiteral("temp-password-2"));
        QVERIFY(again != id);
        mgr.deleteStaff(again);
    }

    void fullWorkflow()
    {
        PgRepositories mgr(QStringLiteral("mustafa")), ops(QStringLiteral("nour")), sales(QStringLiteral("salma"));

        // 1. Manager sends the event
        EventDraft d;
        d.client = QStringLiteral("Test Client %1").arg(QDateTime::currentMSecsSinceEpoch());
        d.name = QStringLiteral("Workflow Test Summit");
        d.city = QStringLiteral("Lisbon");
        d.checkIn = QDate::currentDate().addDays(50);
        d.checkOut = d.checkIn.addDays(3);
        d.rooms = 30;
        d.optionsDue = QDate::currentDate().addDays(3);
        const int eventId = mgr.sendEvent(d);
        QVERIFY(eventId > 0);
        QVERIFY_THROWS_EXCEPTION(DomainError, sales.event(eventId));   // not visible to Sales yet

        // 2. Operations adds two options and submits
        HotelOption a;
        a.eventId = eventId;
        a.hotel = QStringLiteral("Test Harbour Hotel");
        a.netRate = 100;
        a.roomsAvailable = 20;
        HotelOption b = a;
        b.hotel = QStringLiteral("Test Hill Hotel");
        b.netRate = 80;
        const int optA = ops.addOption(a);
        const int optB = ops.addOption(b);
        QCOMPARE(ops.submitOptions(eventId), 2);
        QVERIFY_THROWS_EXCEPTION(DomainError, ops.deleteOption(optA));   // locked once submitted
        QCOMPARE(sales.event(eventId).status, EventStatus::OptionsSubmitted);
        QCOMPARE(sales.optionsForEvent(eventId).size(), 2);

        // 3. Sales quotes, sends and confirms
        const int q = sales.saveQuotation(eventId, {{optA, 20, 20}, {optB, 10, 25}}, QStringLiteral("test"));
        const auto quotes = sales.quotations(eventId);
        QCOMPARE(quotes.last().lines.size(), 2);
        QCOMPARE(quotes.last().lines.first().clientRate, 120.0);
        sales.markSent(q);
        QCOMPARE(sales.event(eventId).status, EventStatus::Quoted);
        sales.confirmDeal(q);
        QCOMPARE(mgr.event(eventId).status, EventStatus::DealConfirmed);

        // Manager has the invoice: (20*120 + 10*100) * 3 nights
        double invoice = 0;
        for (const auto &f : mgr.eventFinance())
            if (f.eventId == eventId)
                invoice = f.revenue;
        QCOMPARE(invoice, 10200.0);

        // 4. Operations books one above quote, the other is not available
        QVector<Booking> mine;
        for (const auto &bk : ops.bookings())
            if (bk.eventId == eventId)
                mine << bk;
        QCOMPARE(mine.size(), 2);
        BookingRecord r;
        r.bookingId = mine[0].id;
        r.gtbedsRef = QStringLiteral("GTB-B-TEST");
        r.bookedNet = mine[0].quotedNet + 5;
        r.rooms = mine[0].rooms;
        QVERIFY(ops.recordBooking(r));   // true = above quote alert
        ops.markUnavailable(mine[1].id, QStringLiteral("Sold out"));

        // Sales sees "failed" without seeing any cost, and offers the first hotel as the alternative
        bool sawFailed = false;
        for (const auto &s : sales.bookingStates(eventId))
            sawFailed |= s.status == QLatin1String("failed");
        QVERIFY(sawFailed);
        sales.replaceFailedBooking(mine[1].id, optA, 20);
        int toBook = 0;
        for (const auto &bk : ops.bookings())
            if (bk.eventId == eventId && bk.status == QLatin1String("to_book"))
                ++toBook;
        QCOMPARE(toBook, 1);

        // 5. Manager records money both ways
        Payment in;
        in.direction = QStringLiteral("from_client");
        in.eventId = eventId;
        in.amount = 5000;
        in.paidOn = QDate::currentDate();
        QVERIFY(mgr.recordPayment(in) > 0);
        Payment out = in;
        out.direction = QStringLiteral("to_gtbeds");
        out.amount = 1000;
        QVERIFY(mgr.recordPayment(out) > 0);
        for (const auto &f : mgr.eventFinance()) {
            if (f.eventId != eventId)
                continue;
            QCOMPARE(f.receivedFromClient, 5000.0);
            QCOMPARE(f.paidToGtbeds, 1000.0);
        }

        // Every step was logged
        int logged = 0;
        for (const auto &act : mgr.activity(QDateTime::currentDateTime().addSecs(-600), 500))
            if (act.eventId == eventId)
                ++logged;
        QVERIFY2(logged >= 9, qPrintable(QString::number(logged)));

        mgr.cancelEvent(eventId, QStringLiteral("test finished"));
    }

    // The client takes only one of the hotels, for part of the event.
    void dealWithSomeHotelsAndNights()
    {
        PgRepositories mgr(QStringLiteral("mustafa")), ops(QStringLiteral("nour")), sales(QStringLiteral("salma"));
        EventDraft d;
        d.client = QStringLiteral("Test Client %1").arg(QDateTime::currentMSecsSinceEpoch());
        d.name = QStringLiteral("Partial Dates Test Expo");
        d.city = QStringLiteral("Porto");
        d.checkIn = QDate::currentDate().addDays(60);
        d.checkOut = d.checkIn.addDays(4);
        d.rooms = 20;
        d.optionsDue = QDate::currentDate().addDays(3);
        const int eventId = mgr.sendEvent(d);
        HotelOption a;
        a.eventId = eventId;
        a.hotel = QStringLiteral("Test River Hotel");
        a.netRate = 100;
        a.roomsAvailable = 20;
        HotelOption b = a;
        b.hotel = QStringLiteral("Test Square Hotel");
        b.netRate = 80;
        ops.addOption(a);
        const int optB = ops.addOption(b);
        ops.submitOptions(eventId);

        // dates outside the event are refused
        QVERIFY_THROWS_EXCEPTION(DomainError, sales.saveQuotation(eventId, {{optB, 10, 25, d.checkIn.addDays(-1), d.checkOut}}, {}));
        QVERIFY_THROWS_EXCEPTION(DomainError, sales.saveQuotation(eventId, {{optB, 10, 25, d.checkIn.addDays(2), d.checkIn.addDays(2)}}, {}));

        // only the second hotel, arriving one day late: 2 nights instead of 4
        const QDate in = d.checkIn.addDays(1), out = d.checkIn.addDays(3);
        const int q = sales.saveQuotation(eventId, {{optB, 10, 25, in, out}}, QStringLiteral("partial"));
        const auto lines = sales.quotations(eventId).last().lines;
        QCOMPARE(lines.size(), 1);
        QCOMPARE(lines.first().checkIn, in);
        QCOMPARE(lines.first().checkOut, out);
        QCOMPARE(lines.first().nights(), 2);
        sales.confirmDeal(q);

        // invoice 10 rooms x 100 x 2 nights, cost 10 x 80 x 2
        bool found = false;
        for (const auto &f : mgr.eventFinance()) {
            if (f.eventId != eventId)
                continue;
            found = true;
            QCOMPARE(f.revenue, 2000.0);
            QCOMPARE(f.cost, 1600.0);
        }
        QVERIFY(found);
        int bookings = 0;
        for (const auto &bk : ops.bookings()) {
            if (bk.eventId != eventId)
                continue;
            ++bookings;
            QCOMPARE(bk.checkIn, in);
            QCOMPARE(bk.nights(), 2);
        }
        QCOMPARE(bookings, 1);
        mgr.cancelEvent(eventId, QStringLiteral("test finished"));
    }
};

QTEST_GUILESS_MAIN(DbSecurityTests)
#include "tst_db_security.moc"
