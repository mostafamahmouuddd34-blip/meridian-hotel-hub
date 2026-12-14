#pragma once
#include "data/Database.h"
#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;

// "Create a new account" from the sign-in window. A Manager approves it with their own
// sign-in name and password; the account is then created through the same Manager-only
// database function used by the Access and roles page.
class CreateAccountDialog : public QDialog {
    Q_OBJECT
public:
    CreateAccountDialog(const ConnectionSettings &server, QWidget *parent = nullptr);
    QString createdLogin() const { return m_created; }

private:
    void create();
    void fail(const QString &message);

    ConnectionSettings m_server;
    QLineEdit *m_managerUser, *m_managerPassword;
    QLineEdit *m_fullName, *m_login, *m_email, *m_password, *m_confirm;
    QComboBox *m_team;
    QLabel *m_error;
    QString m_created;
};
