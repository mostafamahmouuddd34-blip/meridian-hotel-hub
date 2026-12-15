#pragma once
#include "domain/Entities.h"
#include <QVector>

// Every page / capability in the app. The matrix in Permissions.cpp mirrors the roles table in the project brief.
enum class Page {
    SendEvent,        // Manager only
    OpsDashboard,
    AddOptions,
    Bookings,
    SalesDashboard,
    Quotations,
    ConfirmDeals,
    Finance,
    Team,
    Access,
};

namespace Permissions {
bool canOpen(Team team, Page page);
QVector<Page> pagesFor(Team team);   // in sidebar order
Page homePage(Team team);
QString pageTitle(Page page);
QString pageTag(Page page);          // small brass tag shown in the sidebar ("GTBeds")
QString sectionOf(Page page);        // "Manager" / "Operations" / "Sales"

// Data rules
bool canSeeSellingPrices(Team team);  // markup, client rates, profit
bool canSeeGtbedsCosts(Team team);    // booked net, payments to GTBeds
}
