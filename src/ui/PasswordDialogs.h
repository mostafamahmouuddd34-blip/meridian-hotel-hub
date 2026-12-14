#pragma once
#include "data/Database.h"
#include <QDialog>
#include <functional>

class AccessService;
struct AppContext;
class QLabel;
class QLineEdit;

// Signs in on a separate connection as the approving Manager and runs the action with their rights.
// Returns "" on success, or the message to show.
QString runWithManagerApproval(const ConnectionSettings &server, const QString &managerLogin,
                               const QString &managerPassword, const std::function<void(AccessService &)> &action);

// "Forgot password?" on the sign-in window: the person picks a new password, a Manager approves.
class ForgotPasswordDialog : public QDialog {
    Q_OBJECT
public:
    ForgotPasswordDialog(const ConnectionSettings &server, const QString &login, QWidget *parent = nullptr);
    QString login() const;
private:
    void save();
    ConnectionSettings m_server;
    QLineEdit *m_login, *m_password, *m_confirm, *m_managerUser, *m_managerPassword;
    QLabel *m_error;
};

// "Change password" for the signed-in person: current password, then the new one twice.
class ChangePasswordDialog : public QDialog {
    Q_OBJECT
public:
    explicit ChangePasswordDialog(AppContext &ctx, QWidget *parent = nullptr);
private:
    void save();
    AppContext &m_ctx;
    QLineEdit *m_current, *m_password, *m_confirm;
    QLabel *m_error;
};
