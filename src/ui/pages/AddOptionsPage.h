#pragma once
#include "ui/MainWindow.h"
#include "ui/TableModels.h"
#include "ui/Widgets.h"

class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLineEdit;
class QSpinBox;
class QTableView;

// Operations: type each hotel found in GTBeds into a form, see the list for the event, submit to Sales.
class AddOptionsPage : public PageView {
    Q_OBJECT
public:
    explicit AddOptionsPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
    void focusEvent(int eventId) override;
private:
    int currentEventId() const;
    void loadEvent();
    void clearForm();
    void editSelected();
    void saveForm();
    void removeSelected();
    void submit();
    HotelOption selectedOption() const;
    AppContext &m_ctx;
    QComboBox *m_event;
    QLabel *m_summary;
    // form
    QLabel *m_formTitle;
    QLineEdit *m_hotel, *m_roomType, *m_ref, *m_cancellation;
    QComboBox *m_stars, *m_board;
    QDoubleSpinBox *m_distance, *m_net;
    QSpinBox *m_rooms;
    QDateEdit *m_validUntil;
    QPushButton *m_saveBtn, *m_cancelEditBtn;
    QLabel *m_formMessage;
    int m_editingId = 0;
    // list
    RowTableModel *m_model;
    QTableView *m_table;
    QVector<HotelOption> m_options;
    QLabel *m_message;
    QPushButton *m_submitBtn;
    Event m_eventInfo;
    bool m_loading = false;
};
