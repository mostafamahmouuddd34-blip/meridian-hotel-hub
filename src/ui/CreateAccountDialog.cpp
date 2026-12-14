#include "ui/CreateAccountDialog.h"
#include "application/Services.h"
#include "data/PgRepositories.h"
#include "ui/Widgets.h"
#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>

namespace {
const QString kApprovalConnection = QStringLiteral("account-approval");
}

CreateAccountDialog::CreateAccountDialog(const ConnectionSettings &server, QWidget *parent)
    : QDialog(parent), m_server(server)
{
    setWindowTitle(QStringLiteral("Create a new account - Meridian Hotel Operations Hub"));
    setMinimumWidth(520);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(36, 28, 36, 24);
    root->setSpacing(14);
    root->addWidget(Ui::label(QStringLiteral("Create a new account"), QStringLiteral("pageTitle")));
    root->addWidget(Ui::label(QStringLiteral("Fill in the new person's details. A Manager must approve it with their own "
                                             "sign-in name and password."),
                              QStringLiteral("muted")));

    // ---- the new person
    root->addWidget(Ui::label(QStringLiteral("New person"), QStringLiteral("sectionTitle")));
    m_fullName = new QLineEdit;
    m_fullName->setPlaceholderText(QStringLiteral("for example Omar Khaled"));
    m_login = new QLineEdit;
    m_login->setPlaceholderText(QStringLiteral("for example omar"));
    m_email = new QLineEdit;
    m_email->setPlaceholderText(QStringLiteral("optional"));
    m_team = new QComboBox;
    for (Team t : {Team::Operations, Team::Sales, Team::Manager})
        m_team->addItem(teamDisplayName(t), static_cast<int>(t));
    m_password = new QLineEdit;
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setPlaceholderText(QStringLiteral("at least 8 characters"));
    m_confirm = new QLineEdit;
    m_confirm->setEchoMode(QLineEdit::Password);

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(10);
    grid->addWidget(Ui::field(QStringLiteral("Full name"), m_fullName), 0, 0);
    grid->addWidget(Ui::field(QStringLiteral("Sign-in name"), m_login), 0, 1);
    grid->addWidget(Ui::field(QStringLiteral("Email"), m_email), 1, 0);
    grid->addWidget(Ui::field(QStringLiteral("Role"), m_team), 1, 1);
    grid->addWidget(Ui::field(QStringLiteral("Password"), m_password), 2, 0);
    grid->addWidget(Ui::field(QStringLiteral("Type the password again"), m_confirm), 2, 1);
    root->addLayout(grid);

    // ---- Manager approval
    root->addWidget(Ui::label(QStringLiteral("Manager approval"), QStringLiteral("sectionTitle")));
    m_managerUser = new QLineEdit;
    m_managerUser->setPlaceholderText(QStringLiteral("Manager's sign-in name"));
    m_managerPassword = new QLineEdit;
    m_managerPassword->setEchoMode(QLineEdit::Password);
    auto *approval = new QHBoxLayout;
    approval->setSpacing(16);
    approval->addWidget(Ui::field(QStringLiteral("Manager sign-in name"), m_managerUser));
    approval->addWidget(Ui::field(QStringLiteral("Manager password"), m_managerPassword));
    root->addLayout(approval);

    m_error = Ui::label(QString(), QStringLiteral("errorText"));
    m_error->setWordWrap(true);
    m_error->setVisible(false);
    root->addWidget(m_error);

    auto *row = new QHBoxLayout;
    row->addStretch(1);
    auto *cancel = Ui::button(QStringLiteral("Back to sign in"));
    auto *ok = Ui::button(QStringLiteral("Create account"), QStringLiteral("primary"));
    ok->setDefault(true);
    row->addWidget(cancel);
    row->addWidget(ok);
    root->addLayout(row);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, &CreateAccountDialog::create);
    m_fullName->setFocus();
}

void CreateAccountDialog::fail(const QString &message)
{
    m_error->setText(message);
    m_error->setVisible(true);
}

void CreateAccountDialog::create()
{
    QStringList problems;
    if (m_fullName->text().trimmed().isEmpty()) problems << QStringLiteral("Type the full name.");
    if (m_login->text().trimmed().isEmpty()) problems << QStringLiteral("Type a sign-in name.");
    if (m_password->text().size() < 8) problems << QStringLiteral("The password must be at least 8 characters.");
    else if (m_password->text() != m_confirm->text()) problems << QStringLiteral("The two passwords are not the same.");
    if (m_managerUser->text().trimmed().isEmpty() || m_managerPassword->text().isEmpty())
        problems << QStringLiteral("A Manager must type their sign-in name and password to approve.");
    if (!problems.isEmpty()) {
        fail(problems.join(QLatin1Char('\n')));
        return;
    }

    ConnectionSettings c = m_server;
    c.user = m_managerUser->text().trimmed().toLower();
    c.password = m_managerPassword->text();

    Staff s;
    s.fullName = m_fullName->text().trimmed();
    s.login = m_login->text().trimmed().toLower();
    s.email = m_email->text().trimmed();
    s.team = static_cast<Team>(m_team->currentData().toInt());

    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString error;
    try {
        Database::open(c, kApprovalConnection);
        PgRepositories repo(kApprovalConnection);
        const Staff manager = repo.currentStaff();
        if (manager.team != Team::Manager)
            throw DomainError(QStringLiteral("Only a Manager can approve a new account. %1 is not a Manager.").arg(c.user));
        Session session(manager);
        AccessService access(session, repo);
        access.createStaff(s, m_password->text());
    } catch (const DomainError &e) {
        error = e.message();
    }
    Database::close(kApprovalConnection);
    QApplication::restoreOverrideCursor();
    m_managerPassword->clear();

    if (!error.isEmpty()) {
        fail(error);
        return;
    }
    m_created = s.login;
    Ui::showInfo(this, QStringLiteral("Account created"), QStringLiteral("Account created for %1 (%2). Sign in as \"%3\" with the password you chose.")
                           .arg(s.fullName, teamDisplayName(s.team), s.login));
    accept();
}
