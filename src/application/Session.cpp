#include "application/Session.h"

void Session::require(std::initializer_list<Team> teams) const
{
    if (!isSignedIn() || !m_staff.active)
        throw DomainError(QStringLiteral("Please sign in again."));
    if (team() == Team::Manager)
        return;
    for (Team t : teams)
        if (t == team())
            return;
    throw DomainError(QStringLiteral("Permission denied: the %1 role cannot do this.").arg(teamDisplayName(team())));
}
