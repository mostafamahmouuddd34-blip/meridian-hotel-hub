#pragma once
#include "ui/MainWindow.h"
#include "ui/TableModels.h"
#include "ui/Widgets.h"

class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLineEdit;

// Manager: what clients owe, what is owed to GTBeds, payments both ways, profit and alerts.
class FinancePage : public PageView {
    Q_OBJECT
public:
    explicit FinancePage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
private:
    void recordPayment();
    void fillPaymentDefaults();
    AppContext &m_ctx;
    QHBoxLayout *m_tiles;
    QVBoxLayout *m_alerts;
    RowTableModel *m_profit, *m_receivables, *m_payables, *m_payments;
    QComboBox *m_direction, *m_eventBox;
    QDoubleSpinBox *m_amount;
    QDateEdit *m_paidOn;
    QLineEdit *m_method, *m_reference;
    QLabel *m_message;
    QVector<EventFinance> m_rows;
};
