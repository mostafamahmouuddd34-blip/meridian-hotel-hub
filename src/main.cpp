// Meridian Hotel Operations Hub - Windows desktop app (Qt 6 Widgets + PostgreSQL).
#include "data/Database.h"
#include "ui/LoginDialog.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "ui/Widgets.h"
#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Meridian Hotel Operations Hub"));
    QApplication::setOrganizationName(QStringLiteral("Meridian"));
    QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/app.ico")));
    Theme::apply(app);

    for (;;) {
        LoginDialog login;
        if (login.exec() != QDialog::Accepted)
            return 0;

        int rc = 0;
        {
            AppContext ctx;
            if (!Ui::guarded(nullptr, [&] { ctx.signIn(); })) {
                Database::close();
                continue;
            }
            MainWindow window(ctx);
            window.show();
            rc = QApplication::exec();
        }
        Database::close();
        if (rc != MainWindow::kSignOutExitCode)
            return rc;
    }
}
