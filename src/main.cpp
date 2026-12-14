// Meridian Hotel Operations Hub - Windows desktop app (Qt 6 Widgets + PostgreSQL).
#include "data/Database.h"
#include "ui/LoginDialog.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "ui/Widgets.h"
#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QLockFile>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
#ifdef Q_OS_WIN
// Brings the visible windows of the already-running copy to the front.
void activateRunningCopy(qint64 pid)
{
    struct Ctx { DWORD pid; } ctx{static_cast<DWORD>(pid)};
    EnumWindows(
        [](HWND hwnd, LPARAM lp) -> BOOL {
            DWORD owner = 0;
            GetWindowThreadProcessId(hwnd, &owner);
            if (owner == reinterpret_cast<Ctx *>(lp)->pid && IsWindowVisible(hwnd) && GetWindow(hwnd, GW_OWNER) == nullptr) {
                if (IsIconic(hwnd))
                    ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));
}
#endif
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Only one copy at a time: a second start just shows the copy that is already open.
    QLockFile lock(QDir::temp().filePath(QStringLiteral("meridian-hotel-operations-hub.lock")));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(100)) {
        qint64 pid = 0;
        QString host, appName;
        if (lock.getLockInfo(&pid, &host, &appName)) {
#ifdef Q_OS_WIN
            activateRunningCopy(pid);
#endif
        }
        return 0;
    }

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
