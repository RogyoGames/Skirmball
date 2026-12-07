#include "MatchPreparation.h"

namespace Skirmball
{
void FFleetComposition::Select(EFleetMode Mode)
{
    SelectedMode = Mode;
    if (Mode == EFleetMode::Custom) { bHasDraft = true; }
    else
    {
        LastAutomatic = Mode;
        if (bHasDraft) { return; }
        Targets = Mode == EFleetMode::Reinforced ? std::array<int, RoleCount>{10,14,8,8,8,8,8,1,8}
                                                 : std::array<int, RoleCount>{2,3,1,2,1,2,1,1,8};
    }
}

void FFleetComposition::Edit(int Role, int Quantity)
{
    if (Role < 0 || Role >= RoleCount) { return; }
    Select(EFleetMode::Custom);
    Targets[Role] = std::clamp(Quantity, 0, Limit(Role));
}

void FFleetComposition::Clear()
{
    Select(EFleetMode::Custom);
    Targets.fill(0);
}
}
