#pragma once
#include "ArenaGeometry.h"
#include "MatchPreparation.h"
#include <array>
#include <cstdint>

namespace Skirmball
{
class FSportMatch;

enum class EFleetRole : uint8_t { Heavy, Rapid, Artillery, Diffuser, Epicentre, Barricade, Carrier, Cleaner, Ambulance };

struct FAutomaton
{
    FPoint Position;
    FPoint Heading {1,0};
    FPoint PreviousPosition, PreviousHeading {1,0};
    unsigned AttackCount = 0;
    float Age = 0;
    float ActionAge = 9.f;
    float ReturnDistance = 0;
    int Id = 0;
    int Health = 4;
    int Gate = 0;
    int Passenger = -1;
    EFleetRole Role = EFleetRole::Rapid;
    bool bReturning = false;
};

class FStadiumFleet
{
public:
    // Seven field roles can request 64 units and the two service roles eight each.
    static constexpr int Capacity = 7 * 64 + 2 * 8;
    void Step(FSportMatch& Match);
    const FAutomaton& Unit(int Index) const { return Units[Index]; }
    bool GateOpen(int Gate, float MatchTime) const { return GateUntil[Gate] > MatchTime; }
    int Count() const { return Used; }
    int DirtCount() const { return WreckCount; }
    FPoint Dirt(int Index) const { return Wrecks[Index]; }
    void Hit(int Index, int Damage);
    void SetReinforced(bool Enabled) { Composition.Select(Enabled ? EFleetMode::Reinforced : EFleetMode::Standard); }
    void Configure(const FFleetComposition& Setup, EAiLevel Difficulty);
    void PreparePressure();
private:
    void Spawn(EFleetRole Role, int Passenger = -1);
    void SpawnAt(EFleetRole Role,int Passenger,int Gate,FPoint Position,FPoint Heading);
    void Advance(FSportMatch& Match, FAutomaton& Unit);
    void DispatchWave(float MatchTime);
    std::array<FAutomaton, Capacity> Units {};
    std::array<FPoint, Capacity> Wrecks {};
    int WreckCount = 0;
    int Used = 0;
    int NextId = 16;
    int Dispatch = 0;
    int NextGate = 0;
    FFleetComposition Composition;
    EAiLevel Level = EAiLevel::Medium;
    float Time = 0.f;
    std::array<float, 4> GateUntil {};
    float NextDispatchSeconds = 5.f;
    std::array<int, FFleetComposition::RoleCount> Present {};
};
}
