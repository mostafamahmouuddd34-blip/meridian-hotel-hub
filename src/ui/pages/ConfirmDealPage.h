#pragma once
#include "ui/MainWindow.h"
#include "ui/TableModels.h"
#include "ui/Widgets.h"

class QComboBox;
class QTableView;

// Sales: confirm the deal when the client accepts (sends it to Manager and Operations),
// follow booking progress and replace hotels Operations could not book.
class ConfirmDealPage : public PageView {
    Q_OBJECT
public:
    explicit ConfirmDealPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
    void focusEvent(int eventId) override;
private:
    void loadEvent();
    void confirm();
    void editQuote();
    AppContext &m_ctx;
    QComboBox *m_event;
    QLabel *m_summary, *m_message;
    RowTableModel *m_lines;
    QLabel *m_total;
    QPushButton *m_confirmBtn, *m_editBtn;
    QVBoxLayout *m_failed;
    RowTableModel *m_progress;
    Quotation m_quote;
    Event m_current;
    bool m_loading = false;
};
