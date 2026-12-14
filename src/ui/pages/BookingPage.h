#pragma once
#include "ui/MainWindow.h"
#include "ui/TableModels.h"
#include "ui/Widgets.h"

class QCheckBox;
class QDateEdit;
class QDoubleSpinBox;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QTableView;

// Operations: record what was booked in GTBeds, or mark a hotel as not available.
class BookingPage : public PageView {
    Q_OBJECT
public:
    explicit BookingPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
    void focusEvent(int eventId) override;
private:
    void showSelected();
    void record();
    void notAvailable();
    void updateAlert();
    Booking selected() const;
    AppContext &m_ctx;
    QVector<Booking> m_bookings;
    QVector<Booking> m_visible;
    QCheckBox *m_showAll;
    RowTableModel *m_model;
    QTableView *m_table;
    QFrame *m_form;
    QLabel *m_formTitle, *m_formInfo, *m_alert, *m_message;
    QLineEdit *m_ref, *m_conf;
    QDoubleSpinBox *m_net;
    QSpinBox *m_rooms;
    QDateEdit *m_freeCancel, *m_payBy;
    QPlainTextEdit *m_guests;
    QPushButton *m_recordBtn, *m_failBtn;
    QVBoxLayout *m_alerts;
    int m_focusEvent = 0;
};
