#pragma once
#include "ui/MainWindow.h"
#include "ui/TableModels.h"
#include "ui/Widgets.h"

class QComboBox;
class QLineEdit;
class QTableView;

// Manager: create staff (PostgreSQL logins), change role, switch access off/on, reset passwords.
class AccessPage : public PageView {
    Q_OBJECT
public:
    explicit AccessPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
private:
    Staff selected() const;
    void create();
    AppContext &m_ctx;
    QVector<Staff> m_staff;
    RowTableModel *m_model;
    QTableView *m_table;
    QComboBox *m_newRole, *m_changeRole;
    QLineEdit *m_fullName, *m_login, *m_email, *m_password;
    QLabel *m_message, *m_selectedLabel;
    QPushButton *m_changeBtn, *m_toggleBtn, *m_resetBtn, *m_deleteBtn;
};
