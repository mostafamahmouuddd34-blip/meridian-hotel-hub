#include "ui/PasswordDialogs.h"
#include "application/Services.h"
#include "data/PgRepositories.h"
#include "ui/MainWindow.h"
#include "ui/Widgets.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QLineEdit>

namespace {
QLineEdit *passwordEdit(const QString &placeholder = QString())
{
    auto *e = new QLineEdit;
    e->setEchoMode(QLineEdit::Password);
    e->setPlaceholderText(placeholder);
    return e;
}

QLabel *errorLabel()
{
    auto *l = Ui::label(QString(), QStringLiteral("errorText"));
    l->setWordWrap(true);
    l->setVisible(false);
    return l;
}

void showProblem(QLabel *label, const QString &text)
{
    label->setText(text);
    label->setVisible(true);
}
}

QString runWithManagerApproval(const ConnectionSettings &server, const QString &managerLogin,
                               const QString &managerPassword, const std::function<void(AccessService &)> &action)
{
    static const QString kConn = QStringLiteral("manager-approval");
    ConnectionSettings c = server;
    c.user = managerLogin.trimmed().toLower();
    c.password = managerPassword;
    QString error;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        Database::open(c, kConn);
        PgRepositories repo(kConn);
        const Staff manager = repo.currentStaff();
        if (manager.team != Team::Manager)
            throw DomainError(QStringLiteral("Only a Manager can approve this. %1 is not a Manager.").arg(c.user));
        Session session(manager);
        AccessService access(session, repo);
        action(access);
    } catch (const DomainError &e) {
        error = e.message();
    }
    Database::close(kConn);
    QApplication::restoreOverrideCursor();
    return error;
}

// ------------------------------------------------------------------ Forgot password
ForgotPasswordDialog::ForgotPasswordDialog(const ConnectionSettings &server, const QString &login, QWidget *parent)
    : QDialog(parent), m_server(server)
{
    setWindowTitle(QStringLiteral("Forgot password - Meridian Hotel Operations Hub"));
    setMinimumWidth(520);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(36, 28, 36, 24);
    root->setSpacing(14);
    root->addWidget(Ui::label(QStringLiteral("Forgot your password?"), QStringLiteral("pageTitle")));
    root->addWidget(Ui::label(QStringLiteral("Choose a new password. A Manager must approve the change with their own "
                                             "sign-in name and password, so nobody can take over your account."),
                              QStringLiteral("muted")));

    m_login = new QLineEdit(login);
    m_login->setPlaceholderText(QStringLiteral("your sign-in name"));
    m_password = passwordEdit(QStringLiteral("at least 8 characters"));
    m_confirm = passwordEdit();
    root->addWidget(Ui::field(QStringLiteral("Your sign-in name"), m_login));
    auto *pw = new QHBoxLayout;
    pw->setSpacing(16);
    pw->addWidget(Ui::field(QStringLiteral("New password"), m_password));
    pw->addWidget(Ui::field(QStringLiteral("Type it again"), m_confirm));
    root->addLayout(pw);

    root->addWidget(Ui::label(QStringLiteral("Manager approval"), QStringLiteral("sectionTitle")));
    m_managerUser = new QLineEdit;
    m_managerUser->setPlaceholderText(QStringLiteral("Manager's sign-in name"));
    m_managerPassword = passwordEdit();
    auto *approval = new QHBoxLayout;
    approval->setSpacing(16);
    approval->addWidget(Ui::field(QStringLiteral("Manager sign-in name"), m_managerUser));
    approval->addWidget(Ui::field(QStringLiteral("Manager password"), m_managerPassword));
    root->addLayout(approval);

    m_error = errorLabel();
    root->addWidget(m_error);

    auto *row = new QHBoxLayout;
    row->addStretch(1);
    auto *cancel = Ui::button(QStringLiteral("Back to sign in"));
    auto *ok = Ui::button(QStringLiteral("Change password"), QStringLiteral("primary"));
    ok->setDefault(true);
    row->addWidget(cancel);
    row->addWidget(ok);
    root->addLayout(row);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, &ForgotPasswordDialog::save);
    (login.isEmpty() ? m_login : m_password)->setFocus();
}

QString ForgotPasswordDialog::login() const { return m_login->text().trimmed().toLower(); }

void ForgotPasswordDialog::save()
{
    QStringList problems;
    if (login().isEmpty()) problems << QStringLiteral("Type your sign-in name.");
    if (m_password->text().size() < 8) problems << QStringLiteral("The new password must be at least 8 characters.");
    else if (m_password->text() != m_confirm->text()) problems << QStringLiteral("The two passwords are not the same.");
    if (m_managerUser->text().trimmed().isEmpty() || m_managerPassword->text().isEmpty())
        problems << QStringLiteral("A Manager must type their sign-in name and password to approve.");
    if (!problems.isEmpty()) {
        showProblem(m_error, problems.join(QLatin1Char('\n')));
        return;
    }
    const QString who = login(), pw = m_password->text();
    const QString error = runWithManagerApproval(m_server, m_managerUser->text(), m_managerPassword->text(),
                                                 [&](AccessService &a) { a.resetPasswordFor(who, pw); });
    m_managerPassword->clear();
    if (!error.isEmpty()) {
        showProblem(m_error, error);
        return;
    }
    Ui::showInfo(this, QStringLiteral("Password changed"),
                 QStringLiteral("The password for \"%1\" is changed. Sign in with the new password.").arg(who));
    accept();
}

// ------------------------------------------------------------------ Change my password
ChangePasswordDialog::ChangePasswordDialog(AppContext &ctx, QWidget *parent) : QDialog(parent), m_ctx(ctx)
{
    setWindowTitle(QStringLiteral("Change password - Meridian Hotel Operations Hub"));
    setMinimumWidth(440);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(36, 28, 36, 24);
    root->setSpacing(14);
    root->addWidget(Ui::label(QStringLiteral("Change your password"), QStringLiteral("pageTitle")));
    root->addWidget(Ui::label(QStringLiteral("Signed in as %1.").arg(ctx.session.staff().fullName), QStringLiteral("muted")));
    m_current = passwordEdit();
    m_password = passwordEdit(QStringLiteral("at least 8 characters"));
    m_confirm = passwordEdit();
    root->addWidget(Ui::field(QStringLiteral("Current password"), m_current));
    root->addWidget(Ui::field(QStringLiteral("New password"), m_password));
    root->addWidget(Ui::field(QStringLiteral("Type the new password again"), m_confirm));
    m_error = errorLabel();
    root->addWidget(m_error);
    auto *row = new QHBoxLayout;
    row->addStretch(1);
    auto *cancel = Ui::button(QStringLiteral("Cancel"));
    auto *ok = Ui::button(QStringLiteral("Change password"), QStringLiteral("primary"));
    ok->setDefault(true);
    row->addWidget(cancel);
    row->addWidget(ok);
    root->addLayout(row);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, &ChangePasswordDialog::save);
    m_current->setFocus();
}

void ChangePasswordDialog::save()
{
    if (m_current->text().isEmpty()) {
        showProblem(m_error, QStringLiteral("Type your current password."));
        return;
    }
    // Check the current password with a fresh sign-in on the same server.
    const QSqlDatabase db = Database::connection();
    ConnectionSettings c;
    c.host = db.hostName();
    c.port = db.port();
    c.database = db.databaseName();
    c.user = db.userName();
    c.password = m_current->text();
    static const QString kCheck = QStringLiteral("password-check");
    QString error;
    try {
        Database::open(c, kCheck);
    } catch (const DomainError &) {
        error = QStringLiteral("The current password is not right.");
    }
    Database::close(kCheck);
    if (error.isEmpty()) {
        try {
            m_ctx.access->changeMyPassword(m_password->text(), m_confirm->text());
        } catch (const DomainError &e) {
            error = e.message();
        }
    }
    m_current->clear();
    if (!error.isEmpty()) {
        showProblem(m_error, error);
        return;
    }
    Ui::showInfo(this, QStringLiteral("Password changed"),
                 QStringLiteral("Your password is changed. Use the new one next time you sign in."));
    accept();
}
