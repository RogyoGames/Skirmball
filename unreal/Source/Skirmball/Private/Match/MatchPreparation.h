#pragma once

#include "LockerRoom.h"
#include <algorithm>
#include <array>

namespace Skirmball
{
enum class EAiLevel : uint8_t { Inactive, Low, Medium, High };
enum class EFleetMode : uint8_t { Standard, Reinforced, Custom };

class FFleetComposition
{
public:
    static constexpr int RoleCount = 9;
    static constexpr int CombatRoleCount = 7;
    static constexpr int Limit(int Role) { return Role < 7 ? 64 : 8; }
    void Select(EFleetMode Mode);
    void Edit(int Role, int Quantity);
    void Clear();
    int Target(int Role) const { return Targets[Role]; }
    EFleetMode Mode() const { return SelectedMode; }
    void ToggleAutomatic() { Select(LastAutomatic == EFleetMode::Reinforced ? EFleetMode::Standard : EFleetMode::Reinforced); }
private:
    std::array<int, RoleCount> Targets {2,3,1,2,1,2,1,1,8};
    EFleetMode SelectedMode = EFleetMode::Standard;
    EFleetMode LastAutomatic = EFleetMode::Standard;
    bool bHasDraft = false;
};

// Configuration survives successive rounds. Starting kits belong to a team and jersey number.
struct FMatchPreparation
{
    int TeamSize = 2;
    void SetFormat(int Size);
    bool CanChangeTeam(int Local, uint8_t ConnectedSlots) const;
    bool ChangeTeam(int Local, uint8_t ConnectedSlots);
    FFleetComposition Fleet;
    std::array<EAiLevel, 3> Levels {EAiLevel::Medium, EAiLevel::Medium, EAiLevel::Medium};
    std::array<std::array<FLoadout, 4>, 2> Kits;
    int LocalSeat(int Local) const { return Lineup[Local]; }
    int PlayableLocals(int Devices) const { return std::clamp(Devices, 1, std::min(4, 2 * TeamSize)); }
    FLoadout& LocalKit(int Local)
    {
        const int Seat = LocalSeat(Local);
        return Kits[Seat / TeamSize][Seat % TeamSize];
    }
private:
    int OpposingVacancy(int Local, uint8_t ConnectedSlots) const;
    std::array<int, 8> Lineup {0,1,2,3,4,5,6,7};
};
}
