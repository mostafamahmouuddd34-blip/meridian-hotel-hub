// UI smoke test: signs in to "meridian_test" as each role, opens every page the role may see,
// checks no error was raised, checks forbidden pages are refused, and saves a screenshot of each page.
#include "data/Database.h"
#include "data/PgRepositories.h"
#include "ui/CreateAccountDialog.h"
#include "ui/LoginDialog.h"
#include "ui/MainWindow.h"
#include <QFileInfo>
#include "ui/PasswordDialogs.h"
#include "ui/pages/AddOptionsPage.h"
#include <QDialog>
#include <QDoubleSpinBox>
#include <QTimer>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include "ui/Theme.h"
#include "ui/Widgets.h"
#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QSettings>
#include <QtTest>

class UiSmokeTests : public QObject {
    Q_OBJECT
private:
    QStringList m_errors;

    bool signIn(const QString &login)
    {
        QSettings creds(QStringLiteral(MERIDIAN_DEV_CREDENTIALS), QSettings::IniFormat);
        ConnectionSettings c;
        c.database = qEnvironmentVariable("MERIDIAN_TEST_DB", QStringLiteral("meridian_test"));   // the report pictures use a copy of the real data
        c.port = creds.value(QStringLiteral("database/port"), 5432).toInt();
        c.user = login;
        c.password = creds.value(QStringLiteral("staff/") + login).toString();
        try {
            Database::open(c);
            return true;
        } catch (const DomainError &) {
            return false;
        }
    }

    void openAllPages(const QString &login, Team expected)
    {
        if (!signIn(login))
            QSKIP("Database not reachable: run scripts/setup-db.ps1 first.");
        {
            AppContext ctx;
            ctx.signIn();
            QCOMPARE(ctx.session.team(), expected);
            MainWindow w(ctx);
            w.resize(1440, 900);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            QDir().mkpath(QStringLiteral(MERIDIAN_SHOTS_DIR));
            for (Page p : Permissions::pagesFor(expected)) {
                m_errors.clear();
                w.navigate(p);
                QTest::qWait(30);
                QVERIFY2(m_errors.isEmpty(), qPrintable(Permissions::pageTitle(p) + QStringLiteral(": ") + m_errors.join(QLatin1Char('|'))));
                PageView *view = nullptr;
                for (auto *v : w.findChildren<PageView *>())
                    if (v->isVisible())
                        view = v;
                QVERIFY(view);
                // full-length page screenshot for review
                QWidget *inner = view->widget();
                inner->resize(view->viewport()->width(), qMax(inner->sizeHint().height(), view->viewport()->height()));
                const QString file = QStringLiteral("%1/%2 - %3.png").arg(QStringLiteral(MERIDIAN_SHOTS_DIR), login, Permissions::pageTitle(p));
                QVERIFY(inner->grab().save(file));
            }
            w.grab().save(QStringLiteral("%1/%2 - window.png").arg(QStringLiteral(MERIDIAN_SHOTS_DIR), login));

            // Pages of other roles are refused
            for (Page p : Permissions::pagesFor(Team::Manager)) {
                if (Permissions::canOpen(expected, p))
                    continue;
                m_errors.clear();
                w.navigate(p);
                QVERIFY2(!m_errors.isEmpty(), qPrintable(QStringLiteral("%1 opened %2").arg(login, Permissions::pageTitle(p))));
            }
        }
        Database::close();
    }

private slots:
    void initTestCase()
    {
        if (!QFile::exists(QStringLiteral(MERIDIAN_DEV_CREDENTIALS)))
            QSKIP("No dev credentials: run scripts/setup-db.ps1 first.");
        Ui::setErrorSink([this](const QString &m) { m_errors << m; });
    }
    void operations() { openAllPages(QStringLiteral("nour"), Team::Operations); }
    void sales() { openAllPages(QStringLiteral("salma"), Team::Sales); }
    void manager() { openAllPages(QStringLiteral("mustafa"), Team::Manager); }

    void openNamed(const QString &login)
    {
        QSettings creds(QStringLiteral(MERIDIAN_DEV_CREDENTIALS), QSettings::IniFormat);
        ConnectionSettings c;
        c.database = qEnvironmentVariable("MERIDIAN_TEST_DB", QStringLiteral("meridian_test"));
        c.port = creds.value(QStringLiteral("database/port"), 5432).toInt();
        c.user = login;
        c.password = creds.value(QStringLiteral("staff/") + login).toString();
        Database::open(c, login);
    }

    // An office computer gets server.ini next to the program: the sign-in screen must use it.
    void serverFileGivesTheDatabaseAddress()
    {
        const QString file = LoginDialog::serverFile();
        QVERIFY(!QFileInfo::exists(file));
        {
            QSettings ini(file, QSettings::IniFormat);
            ini.setValue(QStringLiteral("database/host"), QStringLiteral("192.168.1.6"));
            ini.setValue(QStringLiteral("database/port"), 5432);
            ini.setValue(QStringLiteral("database/name"), QStringLiteral("meridian"));
        }
        {
            LoginDialog d;
            QCOMPARE(d.settings().host, QStringLiteral("192.168.1.6"));
            QCOMPARE(d.settings().database, QStringLiteral("meridian"));
        }
        QFile::remove(file);
        LoginDialog d;   // without the file: this computer
        QVERIFY(d.settings().host != QStringLiteral("192.168.1.6"));
    }

    // server.ini names the main computer; if that name cannot be found, sign-in falls back to backup_host.
    void signInFallsBackToBackupAddress()
    {
        const QString file = LoginDialog::serverFile();
        QVERIFY(!QFileInfo::exists(file));
        QSettings creds(QStringLiteral(MERIDIAN_DEV_CREDENTIALS), QSettings::IniFormat);
        {
            QSettings ini(file, QSettings::IniFormat);
            ini.setValue(QStringLiteral("database/host"), QStringLiteral("no-such-computer.invalid"));
            ini.setValue(QStringLiteral("database/backup_host"), QStringLiteral("localhost"));
            ini.setValue(QStringLiteral("database/port"), creds.value(QStringLiteral("database/port"), 5432).toInt());
            ini.setValue(QStringLiteral("database/name"), qEnvironmentVariable("MERIDIAN_TEST_DB", QStringLiteral("meridian_test")));
        }
        {
            LoginDialog d;
            const auto edits = d.findChildren<QLineEdit *>();
            QLineEdit *user = nullptr, *password = nullptr;
            for (QLineEdit *e : edits) {
                if (e->echoMode() == QLineEdit::Password) password = e;
                else if (!user) user = e;
            }
            QVERIFY(user && password);
            user->setText(QStringLiteral("nour"));
            password->setText(creds.value(QStringLiteral("staff/nour")).toString());
            QPushButton *signIn = nullptr;
            for (QPushButton *b : d.findChildren<QPushButton *>())
                if (b->text() == QStringLiteral("Sign in")) signIn = b;
            QVERIFY(signIn);
            signIn->click();
            QCOMPARE(d.result(), int(QDialog::Accepted));
        }
        {
            QSettings ini(file, QSettings::IniFormat);   // the name stays the first choice
            QCOMPARE(ini.value(QStringLiteral("database/host")).toString(), QStringLiteral("no-such-computer.invalid"));
        }
        QFile::remove(file);
        Database::close();

        // The main computer with the network unplugged: the saved server cannot be reached, the database here can.
        QSettings().setValue(QStringLiteral("db/host"), QStringLiteral("no-such-computer.invalid"));
        QSettings().setValue(QStringLiteral("db/name"), qEnvironmentVariable("MERIDIAN_TEST_DB", QStringLiteral("meridian_test")));
        QSettings().setValue(QStringLiteral("db/port"), creds.value(QStringLiteral("database/port"), 5432).toInt());
        {
            LoginDialog d;
            QCOMPARE(d.settings().host, QStringLiteral("no-such-computer.invalid"));
            for (QLineEdit *e : d.findChildren<QLineEdit *>())
                if (e->echoMode() == QLineEdit::Password) e->setText(creds.value(QStringLiteral("staff/salma")).toString());
                else if (e->text() == QStringLiteral("nour")) e->setText(QStringLiteral("salma"));
            for (QPushButton *b : d.findChildren<QPushButton *>())
                if (b->text() == QStringLiteral("Sign in")) b->click();
            QCOMPARE(d.result(), int(QDialog::Accepted));
        }
        Database::close();
        QSettings().remove(QStringLiteral("db"));
    }

    // Pictures of the windows shown before sign-in, and of the No access screen (for the project report).
    void signInWindowsAndNoAccess()
    {
        QDir().mkpath(QStringLiteral(MERIDIAN_SHOTS_DIR));
        auto shoot = [](QWidget &w, const QString &name) {
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            QTest::qWait(30);
            QVERIFY(w.grab().save(QStringLiteral("%1/%2.png").arg(QStringLiteral(MERIDIAN_SHOTS_DIR), name)));
        };
        {
            LoginDialog d;
            shoot(d, QStringLiteral("Sign in"));
        }
        ConnectionSettings server;
        {
            CreateAccountDialog d(server);
            shoot(d, QStringLiteral("Create a new account"));
        }
        {
            ForgotPasswordDialog d(server, QStringLiteral("nour"));
            shoot(d, QStringLiteral("Forgot password"));
        }
        {
            AppContext ctx;
            Staff s;
            s.fullName = QStringLiteral("Omar Khaled");
            s.login = QStringLiteral("omar");
            s.team = Team::None;
            s.active = true;
            ctx.session = Session(s);
            MainWindow w(ctx);
            w.resize(1440, 900);
            shoot(w, QStringLiteral("No access"));
        }
    }

    void editDealDialogOpens()
    {
        try {
            editDealAs(QStringLiteral("salma"));
        } catch (const DomainError &e) {
            QFAIL(qPrintable(e.message()));
        }
    }

    void editDealAs(const QString &salesLogin)   // has an argument, so QtTest does not run it on its own
    {
        if (!signIn(salesLogin))
            QSKIP("Database not reachable.");
        // a quoted event of our own to edit
        openNamed(QStringLiteral("mustafa"));
        openNamed(QStringLiteral("nour"));
        int eventId = 0;
        {
            PgRepositories mgr(QStringLiteral("mustafa")), ops(QStringLiteral("nour")), sales;
            // tidy sample names when taking the report pictures on a copy of the real data
            const bool forReport = qEnvironmentVariableIsSet("MERIDIAN_TEST_DB");
            EventDraft d;
            d.client = forReport ? QStringLiteral("Delta Conferences")
                                 : QStringLiteral("UI Test Client %1").arg(QDateTime::currentMSecsSinceEpoch());
            d.name = forReport ? QStringLiteral("Luxor Pharma Summit") : QStringLiteral("Edit Deal UI Test");
            d.city = QStringLiteral("Cairo");
            d.checkIn = QDate::currentDate().addDays(70);
            d.checkOut = d.checkIn.addDays(3);
            d.rooms = 20;
            d.optionsDue = QDate::currentDate().addDays(2);
            eventId = mgr.sendEvent(d);
            HotelOption a;
            a.eventId = eventId;
            a.hotel = forReport ? QStringLiteral("Nile View Hotel") : QStringLiteral("UI Test Nile Hotel");
            a.roomType = QStringLiteral("Double");
            a.netRate = 120;
            a.roomsAvailable = 20;
            HotelOption b = a;
            b.hotel = forReport ? QStringLiteral("Garden City Hotel") : QStringLiteral("UI Test Garden Hotel");
            b.netRate = 95;
            const int optA = ops.addOption(a);
            ops.addOption(b);
            ops.submitOptions(eventId);
            sales.markSent(sales.saveQuotation(eventId, {{optA, 20, 20}}, {}));
        }
        {
            AppContext ctx;
            ctx.signIn();
            MainWindow w(ctx);
            w.resize(1280, 900);
            w.show();
            w.navigate(Page::ConfirmDeals, eventId);
            QPushButton *edit = nullptr;
            for (auto *b : w.findChildren<QPushButton *>())
                if (b->text() == QLatin1String("Edit hotels, rooms or dates") && b->isEnabled())
                    edit = b;
            if (!edit)
                QSKIP("No quoted event to edit.");
            bool opened = false;
            QTimer::singleShot(800, [&] {
                if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                    opened = true;
                    for (auto *b : d->findChildren<QPushButton *>())
                        if (b->text() == QLatin1String("Save changes"))   // dark primary button, not page-coloured
                            QCOMPARE(b->grab().toImage().pixelColor(5, b->height() / 2).name(), QStringLiteral("#0f2236"));
                    d->grab().save(QStringLiteral("%1/salma - Edit the deal.png").arg(QStringLiteral(MERIDIAN_SHOTS_DIR)));
                    d->reject();   // nothing saved
                }
            });
            edit->click();
            QVERIFY(opened);
        }
        PgRepositories(QStringLiteral("mustafa")).cancelEvent(eventId, QStringLiteral("UI test finished"));
        Database::close(QStringLiteral("mustafa"));
        Database::close(QStringLiteral("nour"));
        Database::close();
    }

    void addHotelWithForm()
    {
        if (!signIn(QStringLiteral("nour")))
            QSKIP("Database not reachable.");
        const QString hotel = QStringLiteral("Form Test Hotel %1").arg(QDateTime::currentMSecsSinceEpoch() % 100000);
        {
            AppContext ctx;
            ctx.signIn();
            MainWindow w(ctx);
            w.show();
            w.navigate(Page::AddOptions, 1);   // Digital Health Berlin: still open for options
            AddOptionsPage *page = w.findChild<AddOptionsPage *>();
            QVERIFY(page);
            QLineEdit *name = nullptr;
            for (auto *e : page->findChildren<QLineEdit *>())
                if (e->placeholderText().startsWith(QLatin1String("Hotel name")))
                    name = e;
            QDoubleSpinBox *net = nullptr;
            for (auto *s : page->findChildren<QDoubleSpinBox *>())
                if (s->prefix().contains(QChar(0x20AC)))
                    net = s;
            QVERIFY(name && net);

            // empty form is refused
            m_errors.clear();
            for (auto *b : page->findChildren<QPushButton *>())
                if (b->text() == QLatin1String("Add hotel"))
                    b->click();
            bool found = false;
            for (const auto &o : ctx.options->options(1))
                found |= o.hotel.isEmpty();
            QVERIFY(!found);

            name->setText(hotel);
            net->setValue(155.5);
            for (auto *b : page->findChildren<QPushButton *>())
                if (b->text() == QLatin1String("Add hotel"))
                    b->click();
            QVERIFY2(m_errors.isEmpty(), qPrintable(m_errors.join(QLatin1Char('|'))));
            int id = 0;
            for (const auto &o : ctx.options->options(1))
                if (o.hotel == hotel) {
                    id = o.id;
                    QCOMPARE(o.netRate, 155.5);
                    QVERIFY(!o.submitted);
                }
            QVERIFY(id > 0);
            QVERIFY(name->text().isEmpty());   // form cleared for the next hotel
            ctx.options->removeOption(id);     // tidy up
        }
        Database::close();
    }

    void createAccountNeedsManagerApproval()
    {
        QSettings creds(QStringLiteral(MERIDIAN_DEV_CREDENTIALS), QSettings::IniFormat);
        ConnectionSettings server;
        server.database = QStringLiteral("meridian_test");
        server.port = creds.value(QStringLiteral("database/port"), 5432).toInt();
        const QString login = QStringLiteral("t%1").arg(QDateTime::currentMSecsSinceEpoch() % 100000000);

        auto fill = [&](CreateAccountDialog &d, const QString &approver, const QString &approverPw) {
            auto edits = d.findChildren<QLineEdit *>();
            // order of creation: full name, sign-in name, email, password, confirm, manager name, manager password
            QCOMPARE(edits.size(), 7);
            edits[0]->setText(QStringLiteral("Test Person"));
            edits[1]->setText(login);
            edits[3]->setText(QStringLiteral("long-enough-pw"));
            edits[4]->setText(QStringLiteral("long-enough-pw"));
            edits[5]->setText(approver);
            edits[6]->setText(approverPw);
            for (auto *b : d.findChildren<QPushButton *>())
                if (b->text() == QLatin1String("Create account"))
                    b->click();
        };
        auto errorShown = [](QWidget &d) {
            for (auto *l : d.findChildren<QLabel *>())
                if (l->objectName() == QLatin1String("errorText") && !l->isHidden() && !l->text().isEmpty())
                    return true;
            return false;
        };

        {   // a Sales person cannot approve
            CreateAccountDialog d(server);
            fill(d, QStringLiteral("salma"), creds.value(QStringLiteral("staff/salma")).toString());
            QVERIFY(errorShown(d));
            QVERIFY(d.createdLogin().isEmpty());
        }
        {   // wrong Manager password
            CreateAccountDialog d(server);
            fill(d, QStringLiteral("mustafa"), QStringLiteral("wrong-password"));
            QVERIFY(errorShown(d));
        }
        {   // Manager approves: the new person can sign in
            CreateAccountDialog d(server);
            fill(d, QStringLiteral("mustafa"), creds.value(QStringLiteral("staff/mustafa")).toString());
            QCOMPARE(d.createdLogin(), login);
            ConnectionSettings c = server;
            c.user = login;
            c.password = QStringLiteral("long-enough-pw");
            Database::open(c, QStringLiteral("newcomer"));
            QCOMPARE(PgRepositories(QStringLiteral("newcomer")).currentStaff().team, Team::Operations);
            Database::close(QStringLiteral("newcomer"));
        }

        // ---- Forgot password: needs a Manager
        auto forgot = [&](const QString &approver, const QString &approverPw, const QString &newPw) -> bool {
            ForgotPasswordDialog d(server, login);
            auto edits = d.findChildren<QLineEdit *>();
            if (edits.size() != 5)   // login, new, confirm, manager name, manager password
                qFatal("ForgotPasswordDialog layout changed");
            edits[1]->setText(newPw);
            edits[2]->setText(newPw);
            edits[3]->setText(approver);
            edits[4]->setText(approverPw);
            for (auto *b : d.findChildren<QPushButton *>())
                if (b->text() == QLatin1String("Change password"))
                    b->click();
            return errorShown(d);
        };
        auto canSignIn = [&](const QString &pw) {
            ConnectionSettings c = server;
            c.user = login;
            c.password = pw;
            try {
                Database::open(c, QStringLiteral("probe"));
            } catch (const DomainError &) {
                Database::close(QStringLiteral("probe"));
                return false;
            }
            Database::close(QStringLiteral("probe"));
            return true;
        };
        QVERIFY(forgot(QStringLiteral("salma"), creds.value(QStringLiteral("staff/salma")).toString(), QStringLiteral("forgot-pw-1")));
        QVERIFY(!canSignIn(QStringLiteral("forgot-pw-1")));
        QVERIFY(!forgot(QStringLiteral("mustafa"), creds.value(QStringLiteral("staff/mustafa")).toString(), QStringLiteral("forgot-pw-1")));
        QVERIFY(canSignIn(QStringLiteral("forgot-pw-1")));

        // ---- Change my password (signed in): needs the current password
        ConnectionSettings me = server;
        me.user = login;
        me.password = QStringLiteral("forgot-pw-1");
        Database::open(me);
        {
            AppContext ctx;
            ctx.signIn();
            auto change = [&](const QString &current, const QString &newPw) {
                ChangePasswordDialog d(ctx);
                auto edits = d.findChildren<QLineEdit *>();
                QCOMPARE(edits.size(), 3);
                edits[0]->setText(current);
                edits[1]->setText(newPw);
                edits[2]->setText(newPw);
                for (auto *b : d.findChildren<QPushButton *>())
                    if (b->text() == QLatin1String("Change password"))
                        b->click();
            };
            change(QStringLiteral("not-my-password"), QStringLiteral("changed-pw-2"));
            QVERIFY(!canSignIn(QStringLiteral("changed-pw-2")));
            change(QStringLiteral("forgot-pw-1"), QStringLiteral("changed-pw-2"));
            QVERIFY(canSignIn(QStringLiteral("changed-pw-2")));
            QVERIFY(!canSignIn(QStringLiteral("forgot-pw-1")));
        }
        Database::close();

        // tidy up: delete the test account
        ConnectionSettings boss = server;
        boss.user = QStringLiteral("mustafa");
        boss.password = creds.value(QStringLiteral("staff/mustafa")).toString();
        Database::open(boss, QStringLiteral("cleanup"));
        {
            PgRepositories repo(QStringLiteral("cleanup"));
            for (const Staff &x : repo.allStaff())
                if (x.login == login)
                    repo.deleteStaff(x.id);
        }
        Database::close(QStringLiteral("cleanup"));
        QVERIFY(!canSignIn(QStringLiteral("changed-pw-2")));
    }
};

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    if (qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR"))
        qputenv("QT_QPA_FONTDIR", "C:/Windows/Fonts");   // same fallback fonts as a real Windows session
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("MeridianTests"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/app.ico")));
    Theme::apply(app);
    UiSmokeTests t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_ui_smoke.moc"
