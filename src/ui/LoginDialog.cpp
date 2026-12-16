#include "ui/LoginDialog.h"
#include "domain/Entities.h"
#include "ui/CreateAccountDialog.h"
#include "ui/PasswordDialogs.h"
#include "ui/Widgets.h"
#include <QApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QShortcut>
#include <QSpinBox>

LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Sign in - Sobih Operation"));
    setMinimumWidth(460);
    QSettings s;

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(36, 32, 36, 28);
    root->setSpacing(16);

    auto *brand = new QHBoxLayout;
    auto *logo = new QLabel;
    logo->setPixmap(QApplication::windowIcon().pixmap(44, 44));
    brand->addWidget(logo);
    auto *names = new QVBoxLayout;
    names->setSpacing(0);
    auto *title = Ui::label(QStringLiteral("Sobih Operation"), QStringLiteral("sectionTitle"));
    names->addWidget(title);
    names->addWidget(Ui::label(QStringLiteral("Event stays desk"), QStringLiteral("muted")));
    brand->addLayout(names, 1);
    root->addLayout(brand);

    root->addWidget(Ui::label(QStringLiteral("Sign in"), QStringLiteral("pageTitle")));

    m_user = new QLineEdit(s.value(QStringLiteral("login/user")).toString());
    m_user->setPlaceholderText(QStringLiteral("for example nour"));
    m_password = new QLineEdit;
    m_password->setEchoMode(QLineEdit::Password);
    root->addWidget(Ui::field(QStringLiteral("Sign-in name"), m_user));
    root->addWidget(Ui::field(QStringLiteral("Password"), m_password));

    m_serverBox = new QWidget;
    auto *server = new QFormLayout(m_serverBox);
    server->setContentsMargins(0, 0, 0, 0);
    // server.ini next to the program (shipped to the office computers) says where the shared database is;
    // without it, the last server used on this computer, else this computer.
    QSettings shipped(serverFile(), QSettings::IniFormat);
    const bool hasFile = QFileInfo::exists(serverFile());
    auto pick = [&](const char *fileKey, const char *userKey, const QVariant &fallback) {
        return hasFile && shipped.contains(QLatin1String(fileKey)) ? shipped.value(QLatin1String(fileKey))
                                                                   : s.value(QLatin1String(userKey), fallback);
    };
    m_host = new QLineEdit(pick("database/host", "db/host", QStringLiteral("localhost")).toString());
    m_port = new QSpinBox;
    m_port->setRange(1, 65535);
    m_port->setValue(pick("database/port", "db/port", 5432).toInt());
    m_database = new QLineEdit(pick("database/name", "db/name", QStringLiteral("meridian")).toString());
    server->addRow(Ui::fieldLabel(QStringLiteral("Server")), m_host);
    server->addRow(Ui::fieldLabel(QStringLiteral("Port")), m_port);
    server->addRow(Ui::fieldLabel(QStringLiteral("Database")), m_database);
    m_serverBox->setVisible(false);
    // Server settings are hidden; Ctrl+Shift+S shows them (only needed when the database is on another computer).
    auto *serverKey = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")), this);
    connect(serverKey, &QShortcut::activated, this, [this] { m_serverBox->setVisible(!m_serverBox->isVisible()); adjustSize(); });
    auto *newAccount = Ui::button(QStringLiteral("Create a new account"), QStringLiteral("link"));
    newAccount->setToolTip(QStringLiteral("Needs a Manager's approval"));
    connect(newAccount, &QPushButton::clicked, this, [this] {
        CreateAccountDialog dlg(settings(), this);
        if (dlg.exec() == QDialog::Accepted) {
            m_user->setText(dlg.createdLogin());
            m_password->clear();
            m_error->setVisible(false);
            m_password->setFocus();
        }
    });
    auto *forgot = Ui::button(QStringLiteral("Forgot password?"), QStringLiteral("link"));
    forgot->setToolTip(QStringLiteral("Choose a new password; a Manager approves it"));
    connect(forgot, &QPushButton::clicked, this, [this] {
        ForgotPasswordDialog dlg(settings(), m_user->text().trimmed().toLower(), this);
        if (dlg.exec() == QDialog::Accepted) {
            m_user->setText(dlg.login());
            m_password->clear();
            m_error->setVisible(false);
            m_password->setFocus();
        }
    });
    auto *links = new QHBoxLayout;
    links->addStretch(1);
    links->addWidget(forgot);
    links->addWidget(newAccount);
    root->addLayout(links);
    root->addWidget(m_serverBox);

    m_error = Ui::label(QString(), QStringLiteral("errorText"));
    m_error->setVisible(false);
    root->addWidget(m_error);

    auto *row = new QHBoxLayout;
    row->addStretch(1);
    auto *cancel = Ui::button(QStringLiteral("Close"));
    auto *ok = Ui::button(QStringLiteral("Sign in"), QStringLiteral("primary"));
    ok->setDefault(true);
    row->addWidget(cancel);
    row->addWidget(ok);
    root->addLayout(row);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, &LoginDialog::trySignIn);
    connect(m_password, &QLineEdit::returnPressed, this, &LoginDialog::trySignIn);
    (m_user->text().isEmpty() ? m_user : m_password)->setFocus();
}

ConnectionSettings LoginDialog::settings() const
{
    ConnectionSettings c;
    c.host = m_host->text().trimmed();
    c.port = m_port->value();
    c.database = m_database->text().trimmed();
    c.user = m_user->text().trimmed().toLower();
    c.password = m_password->text();
    return c;
}

void LoginDialog::trySignIn()
{
    const ConnectionSettings c = settings();
    if (c.user.isEmpty() || c.password.isEmpty()) {
        m_error->setText(QStringLiteral("Type your sign-in name and password."));
        m_error->setVisible(true);
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    // Where to look, in order: the server set here; then, if it cannot be reached, the main computer's
    // saved network address from server.ini (backup_host); then this computer itself, so the main
    // computer (where the database runs) keeps working with no network at all.
    QStringList hosts{c.host};
    if (QFileInfo::exists(serverFile())) {
        QSettings shipped(serverFile(), QSettings::IniFormat);
        const QString backup = shipped.value(QStringLiteral("database/backup_host")).toString().trimmed();
        if (!backup.isEmpty() && c.host == shipped.value(QStringLiteral("database/host")).toString().trimmed())
            hosts << backup;
    }
    hosts << QStringLiteral("localhost");
    hosts.removeDuplicates();
    if (hosts.contains(QStringLiteral("127.0.0.1")) && c.host == QStringLiteral("127.0.0.1"))
        hosts.removeAll(QStringLiteral("localhost"));
    try {
        QString firstError;
        for (int i = 0;; ++i) {
            try {
                ConnectionSettings tryHere = c;
                tryHere.host = hosts.at(i);
                Database::open(tryHere);
                break;
            } catch (const DomainError &e) {
                if (i == 0) firstError = e.message();
                // only "cannot reach" moves on; a wrong password or switched-off access is final
                if (!e.message().startsWith(QLatin1String("Cannot reach")))
                    throw;
                if (i + 1 >= hosts.size())
                    throw DomainError(firstError);   // report the server that was asked for
            }
        }
        QApplication::restoreOverrideCursor();
    } catch (const DomainError &e) {
        QApplication::restoreOverrideCursor();
        m_error->setText(e.message());
        m_error->setVisible(true);
        m_password->selectAll();
        m_password->setFocus();
        return;
    }
    QSettings s;
    s.setValue(QStringLiteral("login/user"), c.user);
    s.setValue(QStringLiteral("db/host"), c.host);
    s.setValue(QStringLiteral("db/port"), c.port);
    s.setValue(QStringLiteral("db/name"), c.database);
    if (QFileInfo::exists(serverFile())) {   // keep the shipped file in step if the server was changed here
        QSettings shipped(serverFile(), QSettings::IniFormat);
        shipped.setValue(QStringLiteral("database/host"), c.host);
        shipped.setValue(QStringLiteral("database/port"), c.port);
        shipped.setValue(QStringLiteral("database/name"), c.database);
    }
    accept();
}

QString LoginDialog::serverFile()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/server.ini");
}
