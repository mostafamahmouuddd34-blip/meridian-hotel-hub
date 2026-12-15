// Unit tests: domain rules and application-layer permission checks (no database needed).
#include "application/GtbedsImport.h"
#include "application/Services.h"
#include "domain/Permissions.h"
#include "domain/Pricing.h"
#include "domain/Scoring.h"
#include <QtTest>

namespace {
Staff person(int id, Team t) { return Staff{id, QStringLiteral("u%1").arg(id), QStringLiteral("User %1").arg(id), QString(), t, true}; }

// In-memory fakes so services can be tested without PostgreSQL.
struct FakeRepo : IStaffRepository, IEventRepository, IOptionRepository, IQuotationRepository, IBookingRepository,
                  IFinanceRepository, IActivityRepository {
    QVector<Event> ev;
    QVector<HotelOption> opts;
    QVector<Booking> books;
    QVector<BookingState> states;
    int sent = 0, submitted = 0, saved = 0, paid = 0;
    // staff
    Staff currentStaff() override { return {}; }
    QVector<Staff> allStaff() override { return {person(2, Team::Operations), person(4, Team::Sales)}; }
    int createStaff(const Staff &, const QString &) override { return 99; }
    void changeTeam(int, Team) override {}
    void setActive(int, bool) override {}
    void resetPassword(int id, const QString &) override { lastReset = id; }
    void changeOwnPassword(const QString &) override { ++ownChanged; }
    void deleteStaff(int id) override { lastDeleted = id; }
    int lastReset = 0, ownChanged = 0, lastDeleted = 0;
    // events
    int sendEvent(const EventDraft &) override { return ++sent; }
    QVector<Event> events() override { return ev; }
    Event event(int id) override { for (auto &e : ev) if (e.id == id) return e; throw DomainError(QStringLiteral("nf")); }
    void cancelEvent(int, const QString &) override {}
    QStringList clientNames() override { return {}; }
    // options
    QVector<HotelOption> optionsForEvent(int id) override { QVector<HotelOption> o; for (auto &x : opts) if (x.eventId == id) o << x; return o; }
    int addOption(const HotelOption &) override { return 1; }
    void updateOption(const HotelOption &) override {}
    void deleteOption(int) override {}
    int submitOptions(int) override { return ++submitted; }
    int attachFile(int, const QString &, const QByteArray &) override { return 1; }
    QVector<AttachedFile> files(int) override { return {}; }
    QByteArray fileContent(int) override { return {}; }
    // quotations
    int saveQuotation(int, const QVector<QuoteLineInput> &, const QString &) override { return ++saved; }
    QVector<Quotation> quotations(int) override { return {}; }
    void markSent(int) override {}
    void confirmDeal(int) override {}
    void replaceFailedBooking(int, int, double) override {}
    // bookings
    QVector<Booking> bookings() override { return books; }
    QVector<BookingState> bookingStates(int) override { return states; }
    bool recordBooking(const BookingRecord &) override { return false; }
    void markUnavailable(int, const QString &) override {}
    // finance
    QVector<EventFinance> eventFinance() override { return {}; }
    QVector<Payment> payments() override { return {}; }
    int recordPayment(const Payment &) override { return ++paid; }
    // activity
    QVector<Activity> activity(const QDateTime &, int) override { return {}; }
};

EventDraft validDraft()
{
    EventDraft d;
    d.client = QStringLiteral("Client");
    d.name = QStringLiteral("Expo");
    d.city = QStringLiteral("Cairo");
    d.checkIn = QDate(2027, 6, 7);
    d.checkOut = QDate(2027, 6, 10);
    d.rooms = 20;
    d.optionsDue = QDate(2027, 1, 10);
    return d;
}
}

class UnitTests : public QObject {
    Q_OBJECT
private slots:
    // ---------------- pricing
    void clientRateRoundsLikeDatabase()
    {
        QCOMPARE(Pricing::clientRate(152, 18), 179.36);
        QCOMPARE(Pricing::clientRate(138, 18), 162.84);
        QCOMPARE(Pricing::clientRate(100, 0), 100.0);
        QCOMPARE(Pricing::clientRate(99.99, 12.5), 112.49);
    }
    void totalsAndMargin()
    {
        QVector<QuotationLine> lines(2);
        lines[0].rooms = 30; lines[0].netRate = 152; lines[0].clientRate = 179.36;
        lines[1].rooms = 20; lines[1].netRate = 138; lines[1].clientRate = 162.84;
        const auto t = Pricing::totals(lines, 4);
        QCOMPARE(t.rooms, 50);
        QCOMPARE(t.sell, 34550.4);   // (30*179.36 + 20*162.84) * 4
        QCOMPARE(t.cost, 29280.0);   // (30*152 + 20*138) * 4
        QVERIFY(qAbs(t.marginPct() - 15.2542) < 0.001);

        // a hotel taken for only 2 of the 4 nights
        auto partial = lines;
        partial[1].checkIn = QDate(2027, 1, 14);
        partial[1].checkOut = QDate(2027, 1, 16);
        const auto p = Pricing::totals(partial, 4);
        QCOMPARE(p.sell, 28036.8);   // 30*179.36*4 + 20*162.84*2
        QCOMPARE(p.cost, 23760.0);   // 30*152*4 + 20*138*2
    }

    void costAlertOnlyForLiveEvents()
    {
        Booking b;
        b.status = QStringLiteral("confirmed");
        b.quotedNet = 205;
        b.bookedNet = 210;
        QVERIFY(b.needsCostAlert());
        b.eventCancelled = true;
        QVERIFY(!b.needsCostAlert());
        b.eventCancelled = false;
        b.bookedNet = 205;
        QVERIFY(!b.needsCostAlert());
    }

    // ---------------- permissions matrix (roles table in the project brief)
    void onlyManagerSendsEvents()
    {
        QVERIFY(Permissions::canOpen(Team::Manager, Page::SendEvent));
        QVERIFY(!Permissions::canOpen(Team::Operations, Page::SendEvent));
        QVERIFY(!Permissions::canOpen(Team::Sales, Page::SendEvent));
    }
    void roleMatrix()
    {
        for (Page p : {Page::OpsDashboard, Page::AddOptions, Page::Bookings}) {
            QVERIFY(Permissions::canOpen(Team::Operations, p));
            QVERIFY(!Permissions::canOpen(Team::Sales, p));
        }
        for (Page p : {Page::SalesDashboard, Page::Quotations, Page::ConfirmDeals}) {
            QVERIFY(Permissions::canOpen(Team::Sales, p));
            QVERIFY(!Permissions::canOpen(Team::Operations, p));
        }
        for (Page p : {Page::Finance, Page::Team, Page::Access}) {
            QVERIFY(!Permissions::canOpen(Team::Operations, p));
            QVERIFY(!Permissions::canOpen(Team::Sales, p));
            QVERIFY(Permissions::canOpen(Team::Manager, p));
        }
        QVERIFY(Permissions::pagesFor(Team::None).isEmpty());
        QCOMPARE(Permissions::pagesFor(Team::Manager).size(), 10);
        QVERIFY(!Permissions::canSeeSellingPrices(Team::Operations));
        QVERIFY(!Permissions::canSeeGtbedsCosts(Team::Sales));
    }

    // ---------------- scoring
    void scoreBounds()
    {
        QCOMPARE(Scoring::score(Team::Operations, 100, 0, 10, 0), 100);
        QCOMPARE(Scoring::score(Team::Operations, 0, 100, 0, 5), 0);
        QCOMPARE(Scoring::score(Team::Sales, 0, 50, 5, 0), 20 + 15 + 30);
        QCOMPARE(Scoring::score(Team::Sales, 0, 150, 99, -3), 100);   // clamped
    }

    // ---------------- validation
    void eventDraftValidation()
    {
        QVERIFY(validDraft().validate().isEmpty());
        EventDraft d = validDraft();
        d.checkOut = d.checkIn;
        d.rooms = 0;
        d.client.clear();
        QCOMPARE(d.validate().size(), 3);
        d = validDraft();
        d.optionsDue = d.checkIn.addDays(1);
        QCOMPARE(d.validate().size(), 1);
    }
    void optionValidation()
    {
        HotelOption o;
        o.hotel = QStringLiteral("Hotel");
        o.netRate = 100;
        QVERIFY(o.validate().isEmpty());
        o.board = QStringLiteral("XX");
        o.netRate = 0;
        QCOMPARE(o.validate().size(), 2);
    }

    // ---------------- GTBeds CSV import
    void csvWithHeader()
    {
        const QString csv = QStringLiteral(
            "Hotel name;Category;Distance (km);Room type;Board;Net rate;Rooms available;Rate valid until;GTBeds ref;Cancellation\n"
            "Westend Messe Inn;4*;2,4;Standard Single;bb;€138,00;25;2027-01-10;GTB-Q-1;Free until 30 days\n"
            "\"Charlotten Suites, Mitte\";★★★★;1.1;Studio;RO;146;18;10/01/2027;GTB-Q-2;Non-refundable\n");
        const auto r = GtbedsImport::parseCsv(csv, 7);
        QCOMPARE(r.options.size(), 2);
        QVERIFY2(r.warnings.isEmpty(), qPrintable(r.warnings.join(QLatin1Char('|'))));
        QCOMPARE(r.options[0].hotel, QStringLiteral("Westend Messe Inn"));
        QCOMPARE(r.options[0].stars, 4);
        QCOMPARE(r.options[0].distanceKm, 2.4);
        QCOMPARE(r.options[0].board, QStringLiteral("BB"));
        QCOMPARE(r.options[0].netRate, 138.0);
        QCOMPARE(r.options[0].roomsAvailable, 25);
        QCOMPARE(r.options[0].validUntil, QDate(2027, 1, 10));
        QCOMPARE(r.options[1].hotel, QStringLiteral("Charlotten Suites, Mitte"));
        QCOMPARE(r.options[1].stars, 4);
        QCOMPARE(r.options[1].validUntil, QDate(2027, 1, 10));
        QCOMPARE(r.options[1].eventId, 7);
    }
    void csvWithoutHeaderAndBadRow()
    {
        const auto r = GtbedsImport::parseCsv(QStringLiteral("Hotel A,5,1,Deluxe,HB,250,10,2027-02-01,REF,Flexible\nHotel B,4,1,Twin,BB,0,5,,,\n"), 1);
        QCOMPARE(r.options.size(), 2);
        QCOMPARE(r.options[0].board, QStringLiteral("HB"));
        QCOMPARE(r.warnings.size(), 1);   // Hotel B has no net rate
    }

    // ---------------- application layer enforces roles
    void servicesRejectWrongRole()
    {
        FakeRepo repo;
        Session ops(person(2, Team::Operations));
        Session sales(person(4, Team::Sales));
        Session mgr(person(1, Team::Manager));

        EventService opsEvents(ops, repo, repo), salesEvents(sales, repo, repo), mgrEvents(mgr, repo, repo);
        QVERIFY_THROWS_EXCEPTION(DomainError, opsEvents.sendEvent(validDraft()));
        QVERIFY_THROWS_EXCEPTION(DomainError, salesEvents.sendEvent(validDraft()));
        QCOMPARE(mgrEvents.sendEvent(validDraft()), 1);

        OptionService salesOptions(sales, repo, repo, repo);
        QVERIFY_THROWS_EXCEPTION(DomainError, salesOptions.submitToSales(1));
        OptionService opsOptions(ops, repo, repo, repo);
        QCOMPARE(opsOptions.submitToSales(1), 1);

        QuotationService opsQuotes(ops, repo, repo, repo, repo);
        QVERIFY_THROWS_EXCEPTION(DomainError, opsQuotes.saveQuotation(1, {{1, 5, 10}}, {}));
        QuotationService salesQuotes(sales, repo, repo, repo, repo);
        QCOMPARE(salesQuotes.saveQuotation(1, {{1, 5, 10}}, {}), 1);
        QVERIFY_THROWS_EXCEPTION(DomainError, salesQuotes.saveQuotation(1, {{1, 0, 10}}, {}));
        QVERIFY_THROWS_EXCEPTION(DomainError, salesQuotes.saveQuotation(1, {}, {}));

        BookingService salesBookings(sales, repo);
        QVERIFY_THROWS_EXCEPTION(DomainError, salesBookings.bookings());

        FinanceService opsFinance(ops, repo, repo), salesFinance(sales, repo, repo), mgrFinance(mgr, repo, repo);
        QVERIFY_THROWS_EXCEPTION(DomainError, opsFinance.eventFinance());
        QVERIFY_THROWS_EXCEPTION(DomainError, salesFinance.payments());
        Payment p;
        p.eventId = 1;
        p.amount = 10;
        QCOMPARE(mgrFinance.recordPayment(p), 1);
        p.amount = 0;
        QVERIFY_THROWS_EXCEPTION(DomainError, mgrFinance.recordPayment(p));

        AccessService opsAccess(ops, repo), mgrAccess(mgr, repo);
        QVERIFY_THROWS_EXCEPTION(DomainError, opsAccess.staff());
        QVERIFY_THROWS_EXCEPTION(DomainError, mgrAccess.changeTeam(1, Team::Sales));   // not yourself
        QCOMPARE(mgrAccess.createStaff(person(0, Team::Sales), QStringLiteral("long-enough")), 99);

        Session nobody;
        EventService none(nobody, repo, repo);
        QVERIFY_THROWS_EXCEPTION(DomainError, none.events());
    }

    void passwordRules()
    {
        FakeRepo repo;
        Session ops(person(2, Team::Operations)), mgr(person(1, Team::Manager)), nobody;
        AccessService opsAccess(ops, repo), mgrAccess(mgr, repo), noAccess(nobody, repo);

        // anyone signed in changes their own password
        opsAccess.changeMyPassword(QStringLiteral("new-password"), QStringLiteral("new-password"));
        QCOMPARE(repo.ownChanged, 1);
        QVERIFY_THROWS_EXCEPTION(DomainError, opsAccess.changeMyPassword(QStringLiteral("short"), QStringLiteral("short")));
        QVERIFY_THROWS_EXCEPTION(DomainError, opsAccess.changeMyPassword(QStringLiteral("new-password"), QStringLiteral("different-1")));
        QVERIFY_THROWS_EXCEPTION(DomainError, noAccess.changeMyPassword(QStringLiteral("new-password"), QStringLiteral("new-password")));
        QCOMPARE(repo.ownChanged, 1);

        // "Forgot password?" needs a Manager
        QVERIFY_THROWS_EXCEPTION(DomainError, opsAccess.resetPasswordFor(QStringLiteral("u4"), QStringLiteral("new-password")));
        mgrAccess.resetPasswordFor(QStringLiteral(" U4 "), QStringLiteral("new-password"));
        QCOMPARE(repo.lastReset, 4);
        QVERIFY_THROWS_EXCEPTION(DomainError, mgrAccess.resetPasswordFor(QStringLiteral("nobody"), QStringLiteral("new-password")));

        // only a Manager deletes, and never their own account
        QVERIFY_THROWS_EXCEPTION(DomainError, opsAccess.deleteStaff(4));
        QVERIFY_THROWS_EXCEPTION(DomainError, mgrAccess.deleteStaff(1));
        QCOMPARE(repo.lastDeleted, 0);
        mgrAccess.deleteStaff(4);
        QCOMPARE(repo.lastDeleted, 4);
    }

    void salesOnlySeesSubmittedEvents()
    {
        FakeRepo repo;
        Event a; a.id = 1; a.status = EventStatus::Sent;
        Event b; b.id = 2; b.status = EventStatus::OptionsSubmitted; b.submittedAt = QDateTime::currentDateTime();
        repo.ev = {a, b};
        Session sales(person(4, Team::Sales));
        QuotationService q(sales, repo, repo, repo, repo);
        const auto list = q.eventsWithOptions();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.first().id, 2);
    }

    void opsTodoOrdersUrgentFirst()
    {
        FakeRepo repo;
        const QDate today(2026, 12, 14);
        Event fresh; fresh.id = 1; fresh.name = QStringLiteral("Far"); fresh.status = EventStatus::Sent; fresh.optionsDue = today.addDays(10);
        Event soon; soon.id = 2; soon.name = QStringLiteral("Soon"); soon.status = EventStatus::Sent; soon.optionsDue = today.addDays(1);
        Event deal; deal.id = 3; deal.name = QStringLiteral("Deal"); deal.status = EventStatus::DealConfirmed; deal.checkIn = today.addDays(60);
        repo.ev = {fresh, soon, deal};
        Booking b; b.id = 1; b.eventId = 3; b.status = QStringLiteral("to_book"); b.rooms = 10;
        repo.books = {b};
        Session ops(person(2, Team::Operations));
        OptionService s(ops, repo, repo, repo);
        const auto todo = s.todo(today);
        QCOMPARE(todo.size(), 3);
        QVERIFY(todo[0].urgent && todo[1].urgent);
        QCOMPARE(todo[2].title, QStringLiteral("New event: Far"));
        QCOMPARE(todo[2].urgent, false);
    }

    void performanceFromActivity()
    {
        const QDate today(2026, 12, 14);
        const Staff ops = person(2, Team::Operations);
        Event e; e.id = 1; e.submittedBy = 2; e.submittedOptions = 3;
        e.createdAt = QDateTime(today.addDays(-3), QTime(9, 0));
        e.submittedAt = QDateTime(today.addDays(-2), QTime(9, 0));
        e.optionsDue = today.addDays(-2);
        Event late; late.id = 2; late.status = EventStatus::Sent; late.opsAssignee = 2; late.optionsDue = today.addDays(-1);
        QVector<Activity> acts{
            {QDateTime(today, QTime(10, 0)), 2, QString(), QStringLiteral("operations"), QStringLiteral("booking_recorded"), 1, QStringLiteral("x"), true},
            {QDateTime(today.addDays(-2), QTime(9, 0)), 2, QString(), QStringLiteral("operations"), QStringLiteral("options_submitted"), 1, QStringLiteral("y"), true},
            {QDateTime(today, QTime(11, 0)), 3, QString(), QStringLiteral("operations"), QStringLiteral("option_added"), 1, QStringLiteral("z"), false}};
        const auto p = computePerformance(ops, today, {e, late}, {}, {}, {}, acts);
        QCOMPARE(p.optionsSubmitted, 3);
        QCOMPARE(p.bookingsRecorded, 1);
        QCOMPARE(p.avgHoursToSubmit, 24.0);
        QCOMPARE(p.onTimePct, 100.0);
        QCOMPARE(p.completedLast7[6], 1);
        QCOMPARE(p.completedLast7[4], 1);
        QCOMPARE(p.today.size(), 1);
        QCOMPARE(p.pending.size(), 1);
        QVERIFY(p.pending.first().overdue);
        QCOMPARE(p.score, Scoring::score(Team::Operations, 100, 0, 2, 1));
    }
};

QTEST_GUILESS_MAIN(UnitTests)
#include "tst_unit.moc"
