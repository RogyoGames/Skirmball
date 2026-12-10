#include "StadiumFleet.h"
#include "MatchMath.h"
#include "SportMatch.h"
#include "SportCourt.h"

namespace Skirmball
{
namespace
{
constexpr EFleetRole Order[] = {EFleetRole::Rapid, EFleetRole::Heavy, EFleetRole::Diffuser, EFleetRole::Barricade,
    EFleetRole::Artillery, EFleetRole::Epicentre, EFleetRole::Carrier};
constexpr int GateOrder[] = {1, 3, 0, 2};


}

void FStadiumFleet::Spawn(EFleetRole Role,int Passenger)
{
    if (Used == Capacity) { return; }
    const int Gate=GateOrder[NextGate++ % 4];
    GateUntil[Gate] = Time + 2.6f;
    const auto Inward=FSportCourt::Inward(Gate);
    SpawnAt(Role,Passenger,Gate,FSportCourt::TunnelEnd(Gate),Inward);
    Units[Used - 1].bInCorridor = Units[Used - 1].bWaitingForGate = true;
}

void FStadiumFleet::DispatchRescue(FSportMatch& Match, int Seat)
{
    if (Used == Capacity || Present[static_cast<int>(EFleetRole::Ambulance)] >= Match.NumPlayers()) { return; }
    for (int I = 0; I < Used; ++I)
    {
        const auto& Bot = Units[I];
        if (Bot.Passenger == Seat && Bot.RescueSlot >= 0 && Rescues[Bot.RescueSlot].Phase != ERescuePhase::Exit) { return; }
    }
    for (int Slot = 0; Slot < static_cast<int>(Rescues.size()); ++Slot)
    {
        if (ActiveRescues & (1u << Slot)) { continue; }
        const auto& Patient = Match.Player(Seat);
        const int Gate = Rescues[Slot].Begin(RescueRoutes, Patient.Position, Patient.Team);
        SpawnAt(EFleetRole::Ambulance, Seat, Gate, FSportCourt::TunnelEnd(Gate), FSportCourt::Inward(Gate));
        Units[Used - 1].RescueSlot = Slot;
        ActiveRescues |= 1u << Slot;
        GateUntil[Gate] = Time + 2.6f;
        return;
    }
}

void FStadiumFleet::SpawnAt(EFleetRole Role,int Passenger,int Gate,FPoint Position,FPoint Heading)
{
    if (Used == Capacity) { return; }
    auto& Bot = Units[Used++];
    Bot = {};
    Bot.Id = NextId++;
    Bot.Role = Role;
    ++Present[static_cast<int>(Role)];
    Bot.Passenger = Passenger;
    Bot.Gate=Gate;
    Bot.PreviousPosition = Bot.Position = Position;
    Bot.PreviousHeading = Bot.Heading = Bot.PreviousAim = Bot.Aim = UnitDirection(Heading, {0, 1});
    switch (Role)
    {
        case EFleetRole::Rapid: Bot.Health = 55; break;
        case EFleetRole::Artillery: Bot.Health = 90; break;
        case EFleetRole::Barricade: Bot.Health = 140; break;
        case EFleetRole::Heavy: Bot.Health = 175; break;
        default: Bot.Health = 70; break;
    }
}

void FStadiumFleet::Hit(int Index, int Damage)
{
    auto& Bot = Units[Index];
    if (!Bot.IsService())
    {
        Bot.Health = std::max(0, Bot.Health - Damage);
    }
}

void FStadiumFleet::PreparePressure()
{
    while (Used < 100)
    {
        Spawn(Order[Dispatch++ % 7]);
        const int I = Used - 1;
        Units[I].bInCorridor = Units[I].bWaitingForGate = false;
        Units[I].PreviousPosition = Units[I].Position = {-26.f + (I % 14) * 4.f, -14.f + (I / 14) * 4.f};
    }
}

void FStadiumFleet::Step(FSportMatch& Match)
{
    Time = Match.ElapsedSeconds();
    for (int I = Used - 1; I >= 0; --I)
    {
        if (Units[I].Health > 0) { continue; }
        const auto& Destroyed = Units[I];
        if (!Destroyed.IsService() && !Destroyed.bReturning && DirtCount() < Capacity)
        {
            Wrecks.emplace_back(Destroyed.Id, Destroyed.Role, Destroyed.Position,
                MatchMath::Atan2(Destroyed.Heading.Y, Destroyed.Heading.X) - 1.57079633f, Time);
        }
        if (Units[I].RescueSlot >= 0) { ActiveRescues &= ~(1u << Units[I].RescueSlot); }
        --Present[static_cast<int>(Units[I].Role)];
        std::move(Units.begin()+I+1, Units.begin()+Used, Units.begin()+I);
        --Used;
    }
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        if (!Match.Player(I).IsDown()) { continue; }
        DispatchRescue(Match, I);
    }
    if (Match.ElapsedSeconds() >= NextDispatchSeconds) { DispatchWave(Match.ElapsedSeconds()); }
    if (DirtCount() >= 4 && Present[static_cast<int>(EFleetRole::Cleaner)] == 0) { Spawn(EFleetRole::Cleaner); }
    const int CountBeforeDispatch = Used;
    LaneLeaders.fill(-1);
    for (int I = 0; I < CountBeforeDispatch; ++I) { Advance(Match, Units[I]); }
    for (int I = 0; I < CountBeforeDispatch; ++I)
    {
        auto& Unit = Units[I];
        if (!Unit.bDirected && (Unit.Velocity.LengthSquared() > 1.e-8f || std::abs(Unit.Turn) > .00001f))
        {
            Unit.Drive(Unit.Position, 0.f, Unit.IsService() || Unit.Role == EFleetRole::Carrier);
        }
    }
}

void FStadiumFleet::Configure(const FFleetComposition& Setup, EAiLevel Difficulty)
{
    Composition = Setup;
    Level = Difficulty;
    NextDispatchSeconds = Composition.Mode() == EFleetMode::Custom ? 0.f : 5.f;
}

void FStadiumFleet::DispatchWave(float MatchTime)
{
    if (Composition.Mode() != EFleetMode::Custom)
    {
        const bool Reinforced = Composition.Mode() == EFleetMode::Reinforced;
        const int Number = std::min((Reinforced ? 64 : 12) - Used, Reinforced ? 4 : 1);
        for (int I = 0; I < Number; ++I) { Spawn(Order[Dispatch++ % 7]); }
        if (Number > 0) { NextDispatchSeconds = Reinforced ? MatchTime + 1.8f : NextDispatchSeconds + 6.f; }
        return;
    }
    for (int Added = 0, Full = 0; Added < 4 && Full < 7 && Used < Capacity;)
    {
        const auto Role = Order[Dispatch++ % 7];
        const int Index = static_cast<int>(Role);
        const int Missing = Composition.Target(Index) - Present[Index];
        const bool ViaCarrier = Role == EFleetRole::Rapid && Composition.Target(6) > 0 && Missing <= 4;
        if (Missing <= 0 || ViaCarrier) { ++Full; continue; }
        Spawn(Role);
        ++Added;
        Full = 0;
    }
    NextDispatchSeconds = MatchTime + .65f;
}

void FStadiumFleet::AdvanceInCorridor(FAutomaton& Unit)
{
    const int Gate = Unit.Gate;
    GateUntil[Gate] = Time + .65f;
    const auto Inward = FSportCourt::Inward(Gate);
    const auto Entry = FSportCourt::Gate(Gate) + Inward * 1.6f;
    const int LeaderIndex = LaneLeaders[Gate];
    LaneLeaders[Gate] = static_cast<int>(&Unit - Units.data());
    float Speed = Unit.Role == EFleetRole::Heavy ? 4.5f : 7.f;
    if (LeaderIndex >= 0)
    {
        const auto& Leader = Units[LeaderIndex];
        const float Free = (Leader.Position - Unit.Position).Dot(Inward) - 2.2f;
        if (Unit.bWaitingForGate && Free < 0.f) { return; }
        Speed = std::clamp(std::sqrt(Leader.Velocity.LengthSquared()) + 3.f * Free, 0.f, Speed);
    }
    Unit.bWaitingForGate = false;
    Unit.Drive(Entry, Speed, true);
    if ((Entry - Unit.Position).LengthSquared() < .04f)
    {
        Unit.bInCorridor = false;
        Unit.EnteredAt = Unit.Age;
    }
}

void FStadiumFleet::Advance(FSportMatch& Match, FAutomaton& Bot)
{
    Bot.PreviousPosition = Bot.Position;
    Bot.PreviousHeading = Bot.Heading;
    Bot.PreviousAim = Bot.Aim;
    Bot.PreviousLeftTrack = Bot.LeftTrack;
    Bot.PreviousRightTrack = Bot.RightTrack;
    Bot.PreviousTravel = Bot.Travel;
    Bot.bDirected = false;
    Bot.Age += FSportMatch::RuleSeconds;
    Bot.ActionAge += FSportMatch::RuleSeconds;
    const FPoint Gate = FSportCourt::Gate(Bot.Gate);
    if (Bot.bInCorridor) { AdvanceInCorridor(Bot); return; }
    if (Bot.Role == EFleetRole::Ambulance)
    {
        auto& Mission = Rescues[Bot.RescueSlot];
        Mission.Step(Match, RescueRoutes, Bot);
        const int Door = Mission.Phase == ERescuePhase::Exit ? Mission.ExitGate : Bot.Gate;
        if ((FSportCourt::Gate(Door) - Bot.Position).LengthSquared() < 36.f) { GateUntil[Door] = Time + .6f; }
        return;
    }
    if (Bot.Role == EFleetRole::Cleaner)
    {
        AdvanceCleaner(Bot);
        return;
    }
    if (Bot.Age - Bot.EnteredAt < 1.6f)
    {
        LaneLeaders[Bot.Gate] = static_cast<int>(&Bot - Units.data());
        Bot.Drive(Gate + FSportCourt::Inward(Bot.Gate)*6.f, 3.f);
        return;
    }
    if (Bot.Role == EFleetRole::Carrier) { AdvanceCarrier(Bot); return; }
    Engage(Match, Bot);
}
}
