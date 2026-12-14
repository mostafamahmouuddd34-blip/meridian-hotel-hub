#pragma once
#include "domain/Entities.h"

// Team performance score out of 100.
//   40 pts  quality: on-time % (Operations) or win rate % (Sales)
//   30 pts  output: tasks completed in the last 7 days (10 or more = full marks)
//   30 pts  backlog: minus 6 points per overdue task (5 or more overdue = 0)
namespace Scoring {
int score(Team team, double onTimePct, double winRatePct, int completedLast7Days, int overdueTasks);
}
