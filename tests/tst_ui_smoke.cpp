// UI smoke test: signs in to "meridian_test" as each role, opens every page the role may see,
// checks no error was raised, checks forbidden pages are refused, and saves a screenshot of each page.
#include "data/Database.h"
#include "ui/MainWindow.h"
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
        c.database = QStringLiteral("meridian_test");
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
    void manager() { openAllPages(QStringLiteral("ahmed"), Team::Manager); }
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
