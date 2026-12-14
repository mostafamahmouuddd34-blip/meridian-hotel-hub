#pragma once
#include "ui/MainWindow.h"
#include "ui/Widgets.h"

// Sales: to-do list and every event with the options Operations submitted.
class SalesDashboardPage : public PageView {
    Q_OBJECT
public:
    explicit SalesDashboardPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
private:
    AppContext &m_ctx;
    TodoList *m_todo;
    Timeline *m_timeline;
    QVBoxLayout *m_events;
};
