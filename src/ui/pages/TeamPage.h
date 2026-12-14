#pragma once
#include "ui/MainWindow.h"
#include "ui/Widgets.h"

// Manager: per person timeline, completed and pending tasks, key numbers, 7-day chart, score.
class TeamPage : public PageView {
    Q_OBJECT
public:
    explicit TeamPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
private:
    QWidget *personCard(const PersonPerformance &p, const QDate &today);
    AppContext &m_ctx;
    QVBoxLayout *m_people;
};
