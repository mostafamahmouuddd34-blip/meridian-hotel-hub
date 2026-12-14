#include "ui/MainWindow.h"
#include "ui/PasswordDialogs.h"
#include "ui/Widgets.h"
#include "ui/pages/AccessPage.h"
#include "ui/pages/AddOptionsPage.h"
#include "ui/pages/BookingPage.h"
#include "ui/pages/ConfirmDealPage.h"
#include "ui/pages/FinancePage.h"
#include "ui/pages/NoAccessPage.h"
#include "ui/pages/OpsDashboardPage.h"
#include "ui/pages/QuotationPage.h"
#include "ui/pages/SalesDashboardPage.h"
#include "ui/pages/SendEventPage.h"
#include "ui/pages/TeamPage.h"
#include <QApplication>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QStackedWidget>

void AppContext::signIn()
{
    session = Session(repo.currentStaff());
    events = std::make_unique<EventService>(session, repo, repo);
    options = std::make_unique<OptionService>(session, repo, repo, repo);
    quotes = std::make_unique<QuotationService>(session, repo, repo, repo, repo);
    bookings = std::make_unique<BookingService>(session, repo);
    finance = std::make_unique<FinanceService>(session, repo, repo);
    team = std::make_unique<TeamService>(session, repo, repo, repo, repo, repo, repo);
    access = std::make_unique<AccessService>(session, repo);
}

MainWindow::MainWindow(AppContext &ctx, QWidget *parent) : QMainWindow(parent), m_ctx(ctx)
{
    setWindowTitle(QStringLiteral("Meridian Hotel Operations Hub"));
    resize(1440, 900);
    setMinimumSize(1100, 700);

    auto *central = new QWidget;
    auto *row = new QHBoxLayout(central);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    row->addWidget(buildSidebar());
    m_stack = new QStackedWidget;
    row->addWidget(m_stack, 1);
    setCentralWidget(central);

    if (ctx.session.team() == Team::None || !ctx.session.staff().active) {
        m_stack->addWidget(new NoAccessPage(ctx));
        return;
    }
    navigate(Permissions::homePage(ctx.session.team()));
}

QWidget *MainWindow::buildSidebar()
{
    auto *side = new QWidget;
    side->setObjectName(QStringLiteral("sidebar"));
    side->setAttribute(Qt::WA_StyledBackground, true);
    auto *l = new QVBoxLayout(side);
    l->setContentsMargins(16, 24, 16, 20);
    l->setSpacing(18);

    // Brand
    auto *brand = new QHBoxLayout;
    auto *logo = new QLabel;
    logo->setPixmap(QApplication::windowIcon().pixmap(40, 40));
    brand->addWidget(logo);
    auto *names = new QVBoxLayout;
    names->setSpacing(0);
    names->addWidget(Ui::label(QStringLiteral("Meridian"), QStringLiteral("brandName")));
    names->addWidget(Ui::label(QStringLiteral("Event stays desk"), QStringLiteral("brandSub")));
    brand->addLayout(names, 1);
    l->addLayout(brand);

    // Signed in as
    const Staff &me = m_ctx.session.staff();
    auto *who = new QVBoxLayout;
    who->setSpacing(6);
    who->addWidget(Ui::label(QStringLiteral("Signed in as"), QStringLiteral("signedInCaption")));
    auto *box = new QFrame;
    box->setObjectName(QStringLiteral("signedInBox"));
    box->setAttribute(Qt::WA_StyledBackground, true);
    auto *bl = new QVBoxLayout(box);
    bl->setContentsMargins(12, 10, 12, 8);
    bl->setSpacing(2);
    bl->addWidget(Ui::label(me.fullName.isEmpty() ? QStringLiteral("Unknown user") : me.fullName, QStringLiteral("signedInName")));
    const QString role = m_ctx.session.team() == Team::Manager ? QStringLiteral("Manager, full access")
                                                               : teamDisplayName(m_ctx.session.team());
    bl->addWidget(Ui::label(role, QStringLiteral("signedInRole")));
    if (!me.email.isEmpty())
        bl->addWidget(Ui::label(me.email, QStringLiteral("signedInEmail")));
    auto *out = new QPushButton(QStringLiteral("Sign out"));
    out->setObjectName(QStringLiteral("signOutButton"));
    out->setCursor(Qt::PointingHandCursor);
    connect(out, &QPushButton::clicked, this, [this] {
        QApplication::exit(kSignOutExitCode);
    });
    auto *pw = new QPushButton(QStringLiteral("Change password"));
    pw->setObjectName(QStringLiteral("signOutButton"));
    pw->setCursor(Qt::PointingHandCursor);
    connect(pw, &QPushButton::clicked, this, [this] {
        ChangePasswordDialog dlg(m_ctx, this);
        dlg.exec();
    });
    bl->addWidget(pw, 0, Qt::AlignLeft);
    bl->addWidget(out, 0, Qt::AlignLeft);
    who->addWidget(box);
    l->addLayout(who);

    // Navigation: only the pages for this role (Manager sees all, grouped)
    auto *nav = new QVBoxLayout;
    nav->setSpacing(2);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    QString section;
    const bool grouped = m_ctx.session.team() == Team::Manager;
    for (Page p : Permissions::pagesFor(m_ctx.session.team())) {
        if (grouped && Permissions::sectionOf(p) != section) {
            section = Permissions::sectionOf(p);
            nav->addWidget(Ui::label(section, QStringLiteral("navHeading")));
        }
        auto *b = new QPushButton(Permissions::pageTitle(p));
        b->setObjectName(QStringLiteral("navButton"));
        if (!Permissions::pageTag(p).isEmpty()) {
            // small brass tag on the right, as in the design
            auto *tagRow = new QHBoxLayout(b);
            tagRow->setContentsMargins(0, 0, 12, 0);
            tagRow->addStretch(1);
            auto *tag = new QLabel(Permissions::pageTag(p));
            tag->setStyleSheet(QStringLiteral("color:#D9B45A;font-size:12px;background:transparent;"));
            tag->setAttribute(Qt::WA_TransparentForMouseEvents);
            tagRow->addWidget(tag);
            b->setToolTip(QStringLiteral("Uses data from GTBeds B2B"));
        }
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        group->addButton(b);
        m_nav.insert(int(p), b);
        connect(b, &QPushButton::clicked, this, [this, p] { navigate(p); });
        nav->addWidget(b);
    }
    l->addLayout(nav);
    l->addStretch(1);

    QString accessText;
    switch (m_ctx.session.team()) {
    case Team::Manager: accessText = QStringLiteral("Full access to every page and activity."); break;
    case Team::Operations: accessText = QStringLiteral("You can open Operations pages only."); break;
    case Team::Sales: accessText = QStringLiteral("You can open Sales pages only."); break;
    case Team::None: accessText = QStringLiteral("No pages are available for your account."); break;
    }
    l->addWidget(Ui::label(accessText, QStringLiteral("accessNote")));
    return side;
}

PageView *MainWindow::createPage(Page page)
{
    switch (page) {
    case Page::SendEvent: return new SendEventPage(m_ctx);
    case Page::OpsDashboard: return new OpsDashboardPage(m_ctx);
    case Page::AddOptions: return new AddOptionsPage(m_ctx);
    case Page::Bookings: return new BookingPage(m_ctx);
    case Page::SalesDashboard: return new SalesDashboardPage(m_ctx);
    case Page::Quotations: return new QuotationPage(m_ctx);
    case Page::ConfirmDeals: return new ConfirmDealPage(m_ctx);
    case Page::Finance: return new FinancePage(m_ctx);
    case Page::Team: return new TeamPage(m_ctx);
    case Page::Access: return new AccessPage(m_ctx);
    }
    return nullptr;
}

void MainWindow::navigate(Page page, int eventId)
{
    if (!m_ctx.session.canOpen(page)) {
        Ui::showError(this, QStringLiteral("Your role cannot open %1.").arg(Permissions::pageTitle(page)));
        return;
    }
    PageView *view = m_pages.value(int(page));
    if (!view) {
        view = createPage(page);
        m_pages.insert(int(page), view);
        m_stack->addWidget(view);
        connect(view, &PageView::navigate, this, [this](Page p, int id) { navigate(p, id); });
    }
    if (auto *b = m_nav.value(int(page)))
        b->setChecked(true);
    m_stack->setCurrentWidget(view);
    Ui::guarded(this, [&] {
        view->refresh();
        if (eventId > 0)
            view->focusEvent(eventId);
    });
}
