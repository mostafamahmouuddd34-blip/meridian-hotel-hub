#include "ui/pages/AccessPage.h"
#include "domain/Permissions.h"
#include "ui/Theme.h"
#include <QComboBox>
#include <QGridLayout>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QRandomGenerator>
#include <QTableView>

namespace {
void addRoles(QComboBox *box)
{
    box->addItem(QStringLiteral("Operations"), int(Team::Operations));
    box->addItem(QStringLiteral("Sales"), int(Team::Sales));
    box->addItem(QStringLiteral("Manager"), int(Team::Manager));
}
QString randomPassword()
{
    static const QString chars = QStringLiteral("abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789");
    QString p;
    for (int i = 0; i < 14; ++i)
        p += chars.at(QRandomGenerator::system()->bounded(chars.size()));
    return p;
}
}

AccessPage::AccessPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Access and roles"),
               QStringLiteral("Each person signs in with their own account. Their role decides which pages and data they can see; "
                              "the database enforces the same rules."),
               parent),
      m_ctx(ctx)
{
    m_model = new RowTableModel({QStringLiteral("Name"), QStringLiteral("Sign-in name"), QStringLiteral("Email"), QStringLiteral("Role"),
                                 QStringLiteral("Access")},
                                this);
    m_table = Ui::table(m_model, true);
    body()->addWidget(m_table);

    // Actions on the selected person
    auto *act = Ui::card();
    auto *al = new QHBoxLayout(act);
    al->setContentsMargins(22, 14, 22, 14);
    al->setSpacing(12);
    m_selectedLabel = Ui::label(QStringLiteral("Select a person above."), QStringLiteral("muted"));
    al->addWidget(m_selectedLabel, 1);
    m_changeRole = new QComboBox;
    addRoles(m_changeRole);
    al->addWidget(m_changeRole);
    m_changeBtn = Ui::button(QStringLiteral("Change role"));
    m_toggleBtn = Ui::button(QStringLiteral("Switch off access"));
    m_resetBtn = Ui::button(QStringLiteral("Reset password"));
    al->addWidget(m_changeBtn);
    al->addWidget(m_toggleBtn);
    al->addWidget(m_resetBtn);
    m_deleteBtn = Ui::button(QStringLiteral("Delete"), QStringLiteral("urgent"));
    m_deleteBtn->setToolTip(QStringLiteral("Delete this account. Their past work stays in the records."));
    al->addWidget(m_deleteBtn);
    body()->addWidget(act);

    m_message = Ui::label(QString());
    m_message->setVisible(false);
    body()->addWidget(m_message);

    // New staff
    body()->addWidget(Ui::label(QStringLiteral("Add a staff member"), QStringLiteral("sectionTitle")));
    auto *form = Ui::card();
    auto *g = new QGridLayout(form);
    g->setContentsMargins(22, 18, 22, 18);
    g->setHorizontalSpacing(16);
    g->setVerticalSpacing(12);
    m_fullName = new QLineEdit;
    m_login = new QLineEdit;
    m_login->setPlaceholderText(QStringLiteral("lowercase, e.g. omar"));
    m_email = new QLineEdit;
    m_newRole = new QComboBox;
    addRoles(m_newRole);
    m_password = new QLineEdit(randomPassword());
    auto *regen = Ui::button(QStringLiteral("New password"), QStringLiteral("link"));
    g->addWidget(Ui::field(QStringLiteral("Full name"), m_fullName), 0, 0);
    g->addWidget(Ui::field(QStringLiteral("Sign-in name"), m_login), 0, 1);
    g->addWidget(Ui::field(QStringLiteral("Email"), m_email), 0, 2);
    g->addWidget(Ui::field(QStringLiteral("Role"), m_newRole), 1, 0);
    g->addWidget(Ui::field(QStringLiteral("First password (give it to them privately)"), m_password), 1, 1);
    g->addWidget(regen, 1, 2, Qt::AlignLeft | Qt::AlignBottom);
    auto *add = Ui::button(QStringLiteral("Add staff member"), QStringLiteral("primary"));
    g->addWidget(add, 2, 2, Qt::AlignRight);
    for (int c = 0; c < 3; ++c)
        g->setColumnStretch(c, 1);
    body()->addWidget(form);

    // Permission matrix (read-only reference)
    body()->addWidget(Ui::label(QStringLiteral("What each role can do"), QStringLiteral("sectionTitle")));
    auto *matrix = new RowTableModel({QStringLiteral("Page"), QStringLiteral("Operations"), QStringLiteral("Sales"), QStringLiteral("Manager")}, this);
    QVector<RowTableModel::Row> rows;
    for (Page p : Permissions::pagesFor(Team::Manager)) {
        RowTableModel::Row r;
        auto yes = [p](Team t) { return Permissions::canOpen(t, p) ? QStringLiteral("Yes") : QStringLiteral("No"); };
        r.cells = {Permissions::pageTitle(p), yes(Team::Operations), yes(Team::Sales), yes(Team::Manager)};
        for (int c = 1; c <= 3; ++c)
            r.colors.insert(c, r.cells.at(c).toString() == QLatin1String("Yes") ? Theme::Green : Theme::Muted);
        rows << r;
    }
    matrix->setRows(rows);
    body()->addWidget(Ui::table(matrix, true));
    body()->addWidget(Ui::label(QStringLiteral("Operations never sees selling prices, markup or profit. Sales sees net rates of submitted "
                                               "options only, never GTBeds booking costs or payments."),
                                QStringLiteral("muted")));

    connect(regen, &QPushButton::clicked, this, [this] { m_password->setText(randomPassword()); });
    connect(add, &QPushButton::clicked, this, &AccessPage::create);
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, [this] {
        const Staff s = selected();
        if (s.id == 0)
            return;
        m_selectedLabel->setText(QStringLiteral("%1 (%2), %3").arg(s.fullName, s.login, teamDisplayName(s.team)));
        m_changeRole->setCurrentIndex(m_changeRole->findData(int(s.team)));
        m_toggleBtn->setText(s.active ? QStringLiteral("Switch off access") : QStringLiteral("Restore access"));
        const bool me = s.id == m_ctx.session.staff().id;
        m_changeBtn->setEnabled(!me);
        m_toggleBtn->setEnabled(!me);
        m_deleteBtn->setEnabled(!me);
    });
    connect(m_deleteBtn, &QPushButton::clicked, this, [this] {
        const Staff s = selected();
        if (s.id == 0)
            return;
        if (!Ui::confirm(this, QStringLiteral("Delete account"),
                         QStringLiteral("Delete the account of %1 (%2)?\n\n"
                                        "They will no longer be able to sign in, and they will disappear from the staff lists. "
                                        "Their name stays on the events, options, quotes and bookings they worked on.\n\n"
                                        "This cannot be undone. To block someone only for a while, use Switch off access instead.")
                             .arg(s.fullName, s.login),
                         QStringLiteral("Delete")))
            return;
        if (Ui::guarded(this, [&] { m_ctx.access->deleteStaff(s.id); })) {
            m_selectedLabel->setText(QStringLiteral("Select a person above."));
            Ui::guarded(this, [this] { refresh(); });
            Ui::setMessage(m_message, QStringLiteral("The account of %1 is deleted.").arg(s.fullName), true);
        }
    });
    connect(m_changeBtn, &QPushButton::clicked, this, [this] {
        const Staff s = selected();
        if (s.id == 0)
            return;
        const Team t = Team(m_changeRole->currentData().toInt());
        if (!Ui::confirm(this, QStringLiteral("Change role"),
                         QStringLiteral("Move %1 to %2? They will see different pages next time they sign in.").arg(s.fullName, teamDisplayName(t)),
                         QStringLiteral("Change role")))
            return;
        if (Ui::guarded(this, [&] { m_ctx.access->changeTeam(s.id, t); })) {
            Ui::guarded(this, [this] { refresh(); });
            Ui::setMessage(m_message, QStringLiteral("%1 is now in %2.").arg(s.fullName, teamDisplayName(t)), true);
        }
    });
    connect(m_toggleBtn, &QPushButton::clicked, this, [this] {
        const Staff s = selected();
        if (s.id == 0)
            return;
        if (s.active && !Ui::confirm(this, QStringLiteral("Switch off access"),
                                     QStringLiteral("%1 will no longer be able to sign in. Their history stays.").arg(s.fullName),
                                     QStringLiteral("Switch off")))
            return;
        if (Ui::guarded(this, [&] { m_ctx.access->setActive(s.id, !s.active); })) {
            Ui::guarded(this, [this] { refresh(); });
            Ui::setMessage(m_message, s.active ? QStringLiteral("Access switched off for %1.").arg(s.fullName)
                                               : QStringLiteral("Access restored for %1.").arg(s.fullName),
                           true);
        }
    });
    connect(m_resetBtn, &QPushButton::clicked, this, [this] {
        const Staff s = selected();
        if (s.id == 0)
            return;
        bool ok = false;
        const QString pw = QInputDialog::getText(this, QStringLiteral("Reset password"),
                                                 QStringLiteral("New password for %1 (at least 8 characters). Give it to them privately.").arg(s.fullName),
                                                 QLineEdit::Normal, randomPassword(), &ok);
        if (!ok)
            return;
        if (Ui::guarded(this, [&] { m_ctx.access->resetPassword(s.id, pw); }))
            Ui::setMessage(m_message, QStringLiteral("Password changed for %1.").arg(s.fullName), true);
    });
}

void AccessPage::refresh()
{
    m_staff = m_ctx.access->staff();
    QVector<RowTableModel::Row> rows;
    for (const auto &s : m_staff) {
        RowTableModel::Row r;
        r.id = s.id;
        r.cells = {s.fullName, s.login, s.email, teamDisplayName(s.team), s.active ? QStringLiteral("Can sign in") : QStringLiteral("Switched off")};
        r.colors.insert(4, s.active ? Theme::Green : Theme::RedText);
        if (s.team == Team::Manager)
            r.colors.insert(3, Theme::Brass);
        rows << r;
    }
    m_model->setRows(rows);
}

Staff AccessPage::selected() const
{
    const int row = m_table->currentIndex().row();
    return row >= 0 && row < m_staff.size() ? m_staff.at(row) : Staff{};
}

void AccessPage::create()
{
    Staff s;
    s.fullName = m_fullName->text().trimmed();
    s.login = m_login->text().trimmed().toLower();
    s.email = m_email->text().trimmed();
    s.team = Team(m_newRole->currentData().toInt());
    if (Ui::guarded(this, [&] { m_ctx.access->createStaff(s, m_password->text()); })) {
        Ui::setMessage(m_message, QStringLiteral("%1 added to %2. They sign in as \"%3\" with the password shown in the form.")
                                      .arg(s.fullName, teamDisplayName(s.team), s.login),
                       true);
        m_fullName->clear();
        m_login->clear();
        m_email->clear();
        Ui::guarded(this, [this] { refresh(); });
    }
}
