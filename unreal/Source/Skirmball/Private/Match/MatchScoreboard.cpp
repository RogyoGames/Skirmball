#include "MatchScoreboard.h"

namespace Skirmball
{
void FMatchScoreboard::Award(int Team)
{
    if (WinningTeam >= 0) { return; }
    ++Goals[Team];
    if (!bPractice && (bGoldenGoal || Goals[Team] >= TargetGoals)) { WinningTeam = Team; }
}

void FMatchScoreboard::CompleteStep()
{
    if (bPractice || CompletedSteps == RegulationSeconds * StepsPerSecond) { return; }
    ++CompletedSteps;
    if (CompletedSteps == RegulationSeconds * StepsPerSecond && WinningTeam < 0)
    {
        bGoldenGoal = Goals[0] == Goals[1];
        if (!bGoldenGoal) { WinningTeam = Goals[0] > Goals[1] ? 0 : 1; }
    }
}
}
