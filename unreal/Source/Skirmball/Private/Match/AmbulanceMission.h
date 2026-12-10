#pragma once
#include "ArenaGeometry.h"
#include "MatchScoreboard.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Skirmball
{
class FSportMatch;
class FRescueNavigation;
struct FAutomaton;
struct FChallenger;
enum class ERescuePhase : uint8_t { Approach, AlignPickup, Pickup, Transport, AlignDelivery, Delivery, Exit };

class FAmbulanceMission
{
public:
    static constexpr int ScanRuleSteps = 48;
    static constexpr float ScanSeconds = float(ScanRuleSteps) / FMatchScoreboard::StepsPerSecond;
    int Begin(FRescueNavigation& Routes, FPoint Patient, int Team);
    void Step(FSportMatch& Match, FRescueNavigation& Routes, FAutomaton& Unit);
    ERescuePhase Phase = ERescuePhase::Approach;
    int ExitGate = 0;
    float ScanProgress() const { return std::clamp(Elapsed / ScanSeconds, 0.f, 1.f); }
    FPoint ScanTarget(const FChallenger& Patient) const;
    FPoint ScanAxis(const FChallenger& Patient) const;
private:
    int SelectGate(FRescueNavigation& Routes, FPoint Target, bool Arriving);
    static FPoint Dock(FPoint Target, FPoint From, bool FlyPast);
    bool Travel(FAutomaton& Unit, FPoint LookAt);
    float DistanceAt(float Time) const;
    FPoint Home;
    std::vector<FPoint> Path, Candidate;
    std::size_t Next = 0;
    float Elapsed = 0.f, Length = 0.f, Age = 0.f, Distance = 0.f, Peak = 0.f, Duration = 0.f;
    bool bFlying = false;
};
}
