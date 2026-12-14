#pragma once
#include "ui/MainWindow.h"
#include "ui/Widgets.h"

// Operations: to-do list, latest activity and hotel options by event.
class OpsDashboardPage : public PageView {
    Q_OBJECT
public:
    explicit OpsDashboardPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
private:
    AppContext &m_ctx;
    TodoList *m_todo;
    Timeline *m_timeline;
    QVBoxLayout *m_events;
};
