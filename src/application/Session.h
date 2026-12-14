#pragma once
#include "domain/Entities.h"
#include "domain/Permissions.h"
#include <initializer_list>

// Who is signed in. Every service checks permissions through this object.
class Session {
public:
    Session() = default;
    explicit Session(const Staff &staff) : m_staff(staff) {}

    const Staff &staff() const { return m_staff; }
    Team team() const { return m_staff.team; }
    bool isSignedIn() const { return m_staff.id > 0; }

    bool canOpen(Page page) const { return Permissions::canOpen(team(), page); }
    // Throws DomainError unless the caller is in one of the teams (Manager is always allowed).
    void require(std::initializer_list<Team> teams) const;

private:
    Staff m_staff;
};
