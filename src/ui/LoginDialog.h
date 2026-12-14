#pragma once
#include "data/Database.h"
#include <QDialog>

class QLineEdit;
class QSpinBox;
class QLabel;
class QWidget;

// Sign in with the employee's own PostgreSQL credentials.
class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(QWidget *parent = nullptr);
    ConnectionSettings settings() const;
    static QString serverFile();   // server.ini next to the program, if present
private:
    void trySignIn();
    QLineEdit *m_user;
    QLineEdit *m_password;
    QLineEdit *m_host;
    QSpinBox *m_port;
    QLineEdit *m_database;
    QLabel *m_error;
    QWidget *m_serverBox;
};
