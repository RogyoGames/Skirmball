#pragma once

#include <array>

namespace Skirmball
{
class FMatchScoreboard
{
public:
    static constexpr int RegulationSeconds = 300;
    static constexpr int GoalLimit = 20;
    static constexpr int CelebrationTicks = 168; // 2.8 seconds at the 60 Hz match clock.
    static constexpr int StepsPerSecond = 120;

    explicit FMatchScoreboard(int GoalsToWin = GoalLimit) : TargetGoals(GoalsToWin) {}
    int Score(int Team) const { return Goals[Team]; }
    int Winner() const { return WinningTeam; }
    int SecondsLeft() const { return RegulationSeconds - CompletedSteps / StepsPerSecond; }
    bool IsGoldenGoal() const { return bGoldenGoal; }
    bool WonByGoalLimit() const { return WinningTeam >= 0 && !bGoldenGoal && Goals[WinningTeam] >= TargetGoals; }
    bool IsPractice() const { return bPractice; }
    void SetPractice(bool Enabled) { bPractice = Enabled; }
    void Award(int Team);
    void CompleteStep();

private:
    int TargetGoals;
    std::array<int, 2> Goals {};
    int CompletedSteps = 0;
    int WinningTeam = -1;
    bool bGoldenGoal = false;
    bool bPractice = false;
};
}
