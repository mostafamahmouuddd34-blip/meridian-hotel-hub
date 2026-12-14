#pragma once
#include "application/Services.h"
#include "data/PgRepositories.h"
#include "domain/Permissions.h"
#include <QHash>
#include <QMainWindow>
#include <memory>

class QButtonGroup;
class QPushButton;
class QStackedWidget;
class PageView;

// Everything a page needs: the signed-in session and the use-case services.
struct AppContext {
    PgRepositories repo;
    Session session;
    std::unique_ptr<EventService> events;
    std::unique_ptr<OptionService> options;
    std::unique_ptr<QuotationService> quotes;
    std::unique_ptr<BookingService> bookings;
    std::unique_ptr<FinanceService> finance;
    std::unique_ptr<TeamService> team;
    std::unique_ptr<AccessService> access;
    void signIn();   // loads the current staff member and builds the services
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(AppContext &ctx, QWidget *parent = nullptr);
    static constexpr int kSignOutExitCode = 42;
    void navigate(Page page, int eventId = 0);
private:
    QWidget *buildSidebar();
    PageView *createPage(Page page);
    AppContext &m_ctx;
    QStackedWidget *m_stack;
    QHash<int, PageView *> m_pages;
    QHash<int, QPushButton *> m_nav;
};
