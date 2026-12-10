#pragma once
#include "ArenaGeometry.h"
#include "MatchPreparation.h"
#include "AmbulanceMission.h"
#include "RescueNavigation.h"
#include <array>
#include <cstdint>
#include <vector>

namespace Skirmball
{
class FSportMatch;

enum class EFleetRole : uint8_t { Heavy, Rapid, Artillery, Diffuser, Epicentre, Barricade, Carrier, Cleaner, Ambulance };

struct FWreckStyle
{
    FPoint Size;
    float Turn, Opacity;
    int Stamp;
    FWreckStyle(int RobotId, EFleetRole Model, float Bearing);
};

struct FWreckMark
{
    static constexpr float WipeSeconds = .56f;
    FPoint Impact, Position;
    FWreckStyle Style;
    int RobotId = 0;
    EFleetRole Role = EFleetRole::Rapid;
    float Created = 0.f, Bearing = 0.f, Cleaning = 0.f;
    FWreckMark(int Id, EFleetRole Model, FPoint At, float Angle, float Time);
};

struct FAutomaton
{
    FPoint Position;
    FPoint Heading {1,0};
    FPoint PreviousPosition, PreviousHeading {1,0};
    unsigned AttackCount = 0;
    float Age = 0;
    float ActionAge = 9.f;
    float Guard = 0.f, Warning = 0.f, WeaponRemaining = -1.f;
    int TargetSeat = -1, SalvoCount = 0, NextSalvoShot = 0, Deliveries = 0;
    float SalvoRotation = 0.f;
    FPoint SalvoTarget, SalvoLaunch, SalvoAxis;
    FPoint Velocity, Aim, PreviousAim;
    float PreviousLeftTrack = 0.f, PreviousRightTrack = 0.f, PreviousTravel = 0.f;
    float EnteredAt = 0.f, Turn = 0.f, RotationSpeed = 0.f;
    float Travel = 0.f, LeftTrack = 0.f, RightTrack = 0.f;
    bool bDirected = false, bInCorridor = false, bWaitingForGate = false;
    int RescueSlot = -1;
    int WreckIndex = -1;
    float BoostRamp = 0.f, ServiceBoost = 0.f;
    bool bClearingBacklog = false, bWiping = false;
    int Id = 0;
    int Health = 4;
    int Gate = 0;
    int Passenger = -1;
    EFleetRole Role = EFleetRole::Rapid;
    bool bReturning = false;
    void Drive(FPoint Target, float Speed, bool Flying = false);
    void Track(FPoint Target);
    float FieldAge() const { return Age - EnteredAt; }
    bool IsService() const { return Role == EFleetRole::Cleaner || Role == EFleetRole::Ambulance; }
    bool Blocks(FPoint Incoming) const
    {
        return Role == EFleetRole::Barricade && Guard > .55f && -Incoming.Dot(Heading) > .38f * std::sqrt(Incoming.LengthSquared());
    }
};

class FStadiumFleet
{
public:
    // Seven field roles can request 64 units and the two service roles eight each.
    static constexpr int Capacity = 7 * 64 + 2 * 8;
    static constexpr float RoundRange = 60.f;
    void Step(FSportMatch& Match);
    const FAutomaton& Unit(int Index) const { return Units[Index]; }
    bool GateOpen(int Gate, float MatchTime) const { return GateUntil[Gate] > MatchTime; }
    int Count() const { return Used; }
    const FAmbulanceMission& Rescue(int Slot) const { return Rescues[Slot]; }
    int DirtCount() const { return static_cast<int>(Wrecks.size()); }
    const FWreckMark& Dirt(int Index) const { return Wrecks[Index]; }
    void Hit(int Index, int Damage);
    void SetReinforced(bool Enabled) { Composition.Select(Enabled ? EFleetMode::Reinforced : EFleetMode::Standard); }
    void Configure(const FFleetComposition& Setup, EAiLevel Difficulty);
    void PreparePressure();
private:
    void Spawn(EFleetRole Role, int Passenger = -1);
    void DispatchRescue(FSportMatch& Match, int Seat);
    FRescueNavigation RescueRoutes;
    std::array<FAmbulanceMission, 8> Rescues;
    uint8_t ActiveRescues = 0;
    void SpawnAt(EFleetRole Role,int Passenger,int Gate,FPoint Position,FPoint Heading);
    void Advance(FSportMatch& Match, FAutomaton& Unit);
    void AdvanceInCorridor(FAutomaton& Unit);
    void AdvanceCarrier(FAutomaton& Unit);
    void AdvanceCleaner(FAutomaton& Cleaner);
    void Engage(FSportMatch& Match, FAutomaton& Unit);
    std::array<int,4> LaneLeaders {-1,-1,-1,-1};
    void DispatchWave(float MatchTime);
    std::array<FAutomaton, Capacity> Units {};
    std::vector<FWreckMark> Wrecks;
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
