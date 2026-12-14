#include "domain/Permissions.h"

namespace {
bool isOpsPage(Page p) { return p == Page::OpsDashboard || p == Page::AddOptions || p == Page::Bookings; }
bool isSalesPage(Page p) { return p == Page::SalesDashboard || p == Page::Quotations || p == Page::ConfirmDeals; }
}

bool Permissions::canOpen(Team team, Page page)
{
    switch (team) {
    case Team::Manager: return true;
    case Team::Operations: return isOpsPage(page);
    case Team::Sales: return isSalesPage(page);
    case Team::None: return false;
    }
    return false;
}

QVector<Page> Permissions::pagesFor(Team team)
{
    static const QVector<Page> manager{Page::SendEvent, Page::Finance, Page::Team, Page::Access};
    static const QVector<Page> ops{Page::OpsDashboard, Page::AddOptions, Page::Bookings};
    static const QVector<Page> sales{Page::SalesDashboard, Page::Quotations, Page::ConfirmDeals};
    switch (team) {
    case Team::Manager: return manager + ops + sales;
    case Team::Operations: return ops;
    case Team::Sales: return sales;
    case Team::None: break;
    }
    return {};
}

Page Permissions::homePage(Team team)
{
    switch (team) {
    case Team::Sales: return Page::SalesDashboard;
    case Team::Manager: return Page::SendEvent;
    default: return Page::OpsDashboard;
    }
}

QString Permissions::pageTitle(Page page)
{
    switch (page) {
    case Page::SendEvent: return QStringLiteral("Send event to Operations");
    case Page::OpsDashboard: return QStringLiteral("Operations dashboard");
    case Page::AddOptions: return QStringLiteral("Add hotel options");
    case Page::Bookings: return QStringLiteral("GTBeds bookings");
    case Page::SalesDashboard: return QStringLiteral("Sales dashboard");
    case Page::Quotations: return QStringLiteral("Quotations");
    case Page::ConfirmDeals: return QStringLiteral("Confirm deals");
    case Page::Finance: return QStringLiteral("Finance");
    case Page::Team: return QStringLiteral("Team performance");
    case Page::Access: return QStringLiteral("Access and roles");
    }
    return {};
}

QString Permissions::pageTag(Page page)
{
    return (page == Page::AddOptions || page == Page::Bookings) ? QStringLiteral("GTBeds") : QString();
}

QString Permissions::sectionOf(Page page)
{
    if (isOpsPage(page)) return QStringLiteral("Operations");
    if (isSalesPage(page)) return QStringLiteral("Sales");
    return QStringLiteral("Manager");
}

bool Permissions::canSeeSellingPrices(Team team) { return team == Team::Sales || team == Team::Manager; }
bool Permissions::canSeeGtbedsCosts(Team team) { return team == Team::Operations || team == Team::Manager; }
