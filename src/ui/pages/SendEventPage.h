#pragma once
#include "ui/MainWindow.h"
#include "ui/TableModels.h"
#include "ui/Widgets.h"

class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QTableView;

// Manager only: send a new event to Operations.
class SendEventPage : public PageView {
    Q_OBJECT
public:
    explicit SendEventPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
private:
    void send();
    void cancelSelected();
    AppContext &m_ctx;
    QComboBox *m_client, *m_roomType, *m_stars, *m_ops, *m_sales;
    QLineEdit *m_name, *m_city, *m_venue;
    QDateEdit *m_checkIn, *m_checkOut, *m_due;
    QSpinBox *m_rooms;
    QDoubleSpinBox *m_budget, *m_km;
    QPlainTextEdit *m_notes;
    QLabel *m_result;
    RowTableModel *m_model;
    QTableView *m_table;
};
