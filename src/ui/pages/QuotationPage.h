#pragma once
#include "ui/MainWindow.h"
#include "ui/TableModels.h"
#include "ui/Widgets.h"

class QComboBox;
class QDoubleSpinBox;
class QPlainTextEdit;
class QTableView;
class QTextBrowser;

// Sales: build a quotation from submitted options (include, rooms, markup), live totals,
// client-facing proposal; save it and mark it sent.
class QuotationPage : public PageView {
    Q_OBJECT
public:
    explicit QuotationPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
    void focusEvent(int eventId) override;
private:
    void loadEvent();
    void updateTotals();
    QString proposalHtml() const;
    int save();
    void markSent();
    void exportPdf();
    AppContext &m_ctx;
    QComboBox *m_event;
    QLabel *m_summary, *m_status, *m_message, *m_roomsCheck;
    QuoteLinesModel *m_model;
    QTableView *m_table;
    QDoubleSpinBox *m_allMarkup;
    QLabel *m_tRooms, *m_tSell, *m_tCost, *m_tProfit, *m_tMargin;
    QPlainTextEdit *m_notes;
    QTextBrowser *m_proposal;
    QPushButton *m_saveBtn, *m_sentBtn;
    Event m_current;
    Quotation m_quote;
    bool m_loading = false;
};
