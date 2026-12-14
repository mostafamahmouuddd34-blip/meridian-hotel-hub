#include "ui/pages/NoAccessPage.h"

NoAccessPage::NoAccessPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("No access"),
               QStringLiteral("Your account is signed in, but it has no role in the Hub yet."), parent)
{
    auto *c = Ui::card();
    auto *l = new QVBoxLayout(c);
    l->setContentsMargins(24, 22, 24, 22);
    l->setSpacing(10);
    l->addWidget(Ui::label(QStringLiteral("Ask the Manager to give you a role"), QStringLiteral("sectionTitle")));
    const QString who = ctx.session.staff().fullName.isEmpty() ? QStringLiteral("This sign-in") : ctx.session.staff().fullName;
    l->addWidget(Ui::label(QStringLiteral("%1 is not in Operations, Sales or Manager, or the access was switched off. "
                                          "The Manager can fix this on the Access and roles page. "
                                          "Then sign out and sign in again.")
                               .arg(who)));
    body()->addWidget(c);
}
