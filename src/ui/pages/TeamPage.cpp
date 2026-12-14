#include "ui/pages/TeamPage.h"
#include "ui/Theme.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>

namespace {
QWidget *number(const QString &caption, const QString &value)
{
    auto *w = new QWidget;
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(0);
    auto *v = Ui::label(value);
    v->setStyleSheet(QStringLiteral("font-size:20px;font-weight:600;"));
    l->addWidget(v);
    l->addWidget(Ui::label(caption, QStringLiteral("bigNumberLabel")));
    return w;
}
}

TeamPage::TeamPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Team performance"),
               QStringLiteral("Built from every action recorded in the Hub. Score = 40 quality + 30 output + 30 backlog."), parent),
      m_ctx(ctx)
{
    m_people = new QVBoxLayout;
    m_people->setSpacing(18);
    body()->addLayout(m_people);
}

void TeamPage::refresh()
{
    const QDate today = QDate::currentDate();
    Ui::clearLayout(m_people);
    const auto people = m_ctx.team->performance(today);
    QString section;
    for (const auto &p : people) {
        const QString s = teamDisplayName(p.staff.team);
        if (s != section) {
            section = s;
            m_people->addWidget(Ui::label(section, QStringLiteral("sectionTitle")));
        }
        m_people->addWidget(personCard(p, today));
    }
    if (people.isEmpty())
        m_people->addWidget(Ui::label(QStringLiteral("No Operations or Sales staff yet. Add them on Access and roles."), QStringLiteral("muted")));
}

QWidget *TeamPage::personCard(const PersonPerformance &p, const QDate &today)
{
    auto *c = Ui::card();
    auto *g = new QGridLayout(c);
    g->setContentsMargins(22, 18, 22, 18);
    g->setHorizontalSpacing(28);
    g->setVerticalSpacing(12);

    // Header: name + score
    auto *head = new QHBoxLayout;
    auto *who = new QVBoxLayout;
    who->setSpacing(2);
    auto *name = Ui::label(p.staff.fullName);
    name->setStyleSheet(QStringLiteral("font-size:20px;font-weight:600;"));
    who->addWidget(name);
    who->addWidget(Ui::label(QStringLiteral("%1 · %2 completed tasks in total").arg(teamDisplayName(p.staff.team)).arg(p.completedTotal),
                             QStringLiteral("muted")));
    head->addLayout(who, 1);
    const QColor scoreColor = p.score >= 75 ? Theme::Green : p.score >= 50 ? Theme::Brass : Theme::RedText;
    auto *score = Ui::label(QStringLiteral("%1<span style='font-size:15px;color:#4A5A6E'> / 100</span>").arg(p.score));
    score->setTextFormat(Qt::RichText);
    score->setStyleSheet(QStringLiteral("font-size:34px;font-weight:700;color:%1;").arg(scoreColor.name()));
    score->setAccessibleName(QStringLiteral("Score %1 out of 100").arg(p.score));
    head->addWidget(score, 0, Qt::AlignTop);
    g->addLayout(head, 0, 0, 1, 3);

    // Key numbers
    auto *nums = new QHBoxLayout;
    nums->setSpacing(24);
    if (p.staff.team == Team::Operations) {
        nums->addWidget(number(QStringLiteral("options submitted"), QString::number(p.optionsSubmitted)));
        nums->addWidget(number(QStringLiteral("bookings recorded"), QString::number(p.bookingsRecorded)));
        nums->addWidget(number(QStringLiteral("avg time to submit"), QStringLiteral("%1 h").arg(p.avgHoursToSubmit, 0, 'f', 0)));
        nums->addWidget(number(QStringLiteral("on time"), Theme::percent(p.onTimePct)));
    } else {
        nums->addWidget(number(QStringLiteral("quotes sent"), QString::number(p.quotesSent)));
        nums->addWidget(number(QStringLiteral("deals confirmed"), QString::number(p.dealsConfirmed)));
        nums->addWidget(number(QStringLiteral("win rate"), Theme::percent(p.winRatePct)));
        nums->addWidget(number(QStringLiteral("value won"), Theme::money(p.valueWon)));
    }
    nums->addStretch(1);
    g->addLayout(nums, 1, 0, 1, 3);

    // Today's timeline
    auto *todayBox = new QVBoxLayout;
    todayBox->addWidget(Ui::label(QStringLiteral("Today"), QStringLiteral("bigNumberLabel")));
    if (p.today.isEmpty()) {
        todayBox->addWidget(Ui::label(QStringLiteral("No activity yet today."), QStringLiteral("muted")));
    } else {
        const QLocale en(QLocale::English);
        for (const auto &a : p.today)
            todayBox->addWidget(Ui::label(QStringLiteral("%1  %2").arg(en.toString(a.at.time(), QStringLiteral("HH:mm")), a.summary)));
    }
    todayBox->addStretch(1);
    g->addLayout(todayBox, 2, 0);

    // Pending tasks
    auto *pendingBox = new QVBoxLayout;
    int overdue = 0;
    for (const auto &t : p.pending)
        overdue += t.overdue ? 1 : 0;
    pendingBox->addWidget(Ui::label(QStringLiteral("Pending (%1, %2 overdue)").arg(p.pending.size()).arg(overdue), QStringLiteral("bigNumberLabel")));
    if (p.pending.isEmpty())
        pendingBox->addWidget(Ui::label(QStringLiteral("Nothing pending."), QStringLiteral("muted")));
    for (const auto &t : p.pending) {
        auto *l = Ui::label(QStringLiteral("%1 · %2 · due %3").arg(t.title, t.detail, Theme::shortDate(t.due)));
        if (t.overdue)
            l->setStyleSheet(QStringLiteral("color:#B3261E;font-weight:600;"));
        pendingBox->addWidget(l);
    }
    pendingBox->addStretch(1);
    g->addLayout(pendingBox, 2, 1);

    // 7-day chart
    auto *chartBox = new QVBoxLayout;
    chartBox->addWidget(Ui::label(QStringLiteral("Completed tasks, last 7 days"), QStringLiteral("bigNumberLabel")));
    auto *chart = new BarChart;
    QVector<int> values;
    QStringList labels;
    const QLocale en(QLocale::English);
    for (int i = 0; i < 7; ++i) {
        values << p.completedLast7[i];
        labels << en.toString(today.addDays(i - 6), QStringLiteral("ddd"));
    }
    chart->setValues(values, labels);
    chartBox->addWidget(chart);
    g->addLayout(chartBox, 2, 2);
    g->setColumnStretch(0, 3);
    g->setColumnStretch(1, 3);
    g->setColumnStretch(2, 2);
    return c;
}
