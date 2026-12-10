#include "MatchPreparation.h"

namespace Skirmball
{
void FMatchPreparation::SetFormat(int Size)
{
    TeamSize = std::clamp(Size, 1, 4);
    for (int I = 0; I < static_cast<int>(Lineup.size()); ++I) { Lineup[I] = I; }
}

int FMatchPreparation::OpposingVacancy(int Local, uint8_t ConnectedSlots) const
{
    if (Local < 0 || Local >= std::min(4, 2 * TeamSize) || !(ConnectedSlots & (1u << Local))) { return -1; }
    const int OtherTeam = 1 - LocalSeat(Local) / TeamSize;
    for (int I = 0; I < 2 * TeamSize; ++I)
    {
        if (LocalSeat(I) / TeamSize == OtherTeam && !(ConnectedSlots & (1u << I))) { return I; }
    }
    return -1;
}

bool FMatchPreparation::CanChangeTeam(int Local, uint8_t ConnectedSlots) const
{
    return OpposingVacancy(Local, ConnectedSlots) >= 0;
}

bool FMatchPreparation::ChangeTeam(int Local, uint8_t ConnectedSlots)
{
    const int Other = OpposingVacancy(Local, ConnectedSlots);
    if (Other < 0) { return false; }
    std::swap(Lineup[Local], Lineup[Other]);
    return true;
}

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
