#include "domain/Scoring.h"
#include <algorithm>
#include <cmath>

int Scoring::score(Team team, double onTimePct, double winRatePct, int completedLast7Days, int overdueTasks)
{
    const double qualityPct = team == Team::Sales ? winRatePct : onTimePct;
    const double quality = 40.0 * std::clamp(qualityPct, 0.0, 100.0) / 100.0;
    const double output = 30.0 * std::min(1.0, std::max(0, completedLast7Days) / 10.0);
    const double backlog = 30.0 * (1.0 - std::min(1.0, std::max(0, overdueTasks) / 5.0));
    return static_cast<int>(std::lround(quality + output + backlog));
}
