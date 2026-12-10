#include "AmbulanceMission.h"
#include "MatchMath.h"
#include "RescueNavigation.h"
#include "SportCourt.h"
#include "SportMatch.h"
#include <limits>

namespace Skirmball
{
namespace
{
void ServicePose(FAutomaton& Unit, FPoint At, FPoint Axis)
{
    const auto Heading = Unit.Heading;
    constexpr float MaxTurn = FSportMatch::RuleSeconds * 10.f;
    const float Angle = std::clamp(MatchMath::Atan2(Heading.X * Axis.Y - Heading.Y * Axis.X, Heading.Dot(Axis)), -MaxTurn, MaxTurn);
    const float C = MatchMath::Cos(Angle), S = MatchMath::Sin(Angle);
    Unit.Heading = {Heading.X * C - Heading.Y * S, Heading.X * S + Heading.Y * C};
    Unit.Turn = Angle;
    Unit.Aim = Unit.Heading;
    const auto Step = At - Unit.Position;
    const float Moved = std::sqrt(Step.LengthSquared());
    Unit.Travel += Moved;
    Unit.LeftTrack += Moved - Angle * .55f;
    Unit.RightTrack += Moved + Angle * .55f;
    Unit.Velocity = Step * (1.f / FSportMatch::RuleSeconds);
    Unit.bDirected = true;
    Unit.Position = At;
}
}

int FAmbulanceMission::Begin(FRescueNavigation& Routes, FPoint Patient, int Team)
{
    Home = FSportCourt::RecoveryPoint(Patient, Team);
    Phase = ERescuePhase::Approach;
    Elapsed = 0.f;
    bFlying = false;
    ExitGate = SelectGate(Routes, Patient, true);
    return ExitGate;
}

FPoint FAmbulanceMission::ScanTarget(const FChallenger& Patient) const
{
    return Phase == ERescuePhase::AlignDelivery || Phase == ERescuePhase::Delivery ? Home : Patient.Position;
}

FPoint FAmbulanceMission::ScanAxis(const FChallenger& Patient) const
{
    if (Phase == ERescuePhase::Delivery) { return {Patient.Team == 0 ? 1.f : -1.f, 0.f}; }
    const FPoint Right{Patient.Facing.Y, -Patient.Facing.X};
    return Patient.Facing * MatchMath::Cos(-2.27f) + Right * MatchMath::Sin(-2.27f);
}

FPoint FAmbulanceMission::Dock(FPoint Target, FPoint From, bool FlyPast)
{
    auto Axis = UnitDirection(Target - From, {1, 0});
    if (!FlyPast) { Axis = Axis * -1.f; }
    const FPoint Side {Axis.Y, -Axis.X};
    for (int I = 0; I < 16; ++I)
    {
        const float Angle = ((I + 1) / 2) * (I % 2 == 0 ? 1.f : -1.f) * 3.14159265f / 8.f;
        const auto At = Target + (Axis * MatchMath::Cos(Angle) + Side * MatchMath::Sin(Angle)) * 1.65f;
        if (FRescueNavigation::Clear(At) && !FSportCourt::Blocked(At, Target)) { return At; }
    }
    return FSportCourt::Constrain(Target, .55f);
}

int FAmbulanceMission::SelectGate(FRescueNavigation& Routes, FPoint Target, bool Arriving)
{
    float Best = std::numeric_limits<float>::infinity();
    int Selected = 0;
    Path.clear();
    for (int I = 0; I < 4; ++I)
    {
        const auto Inside = FSportCourt::Gate(I) + FSportCourt::Inward(I) * 2.9f;
        float Cost = Routes.Route(Arriving ? Inside : Target, Arriving ? Target : Inside, Candidate);
        if (Arriving)
        {
            const auto Perch = Dock(Target, Candidate.size() > 1 ? Candidate[Candidate.size() - 2] : Inside, true);
            Candidate.push_back(Perch);
            Cost += std::sqrt((Perch - Target).LengthSquared());
        }
        if (Cost >= Best) { continue; }
        Best = Cost;
        Selected = I;
        Path.clear();
        if (Arriving) { Path.push_back(Inside); }
        Path.insert(Path.end(), Candidate.begin(), Candidate.end());
        if (!Arriving) { Path.push_back(FSportCourt::TunnelEnd(I)); }
    }
    Next = 0;
    return Selected;
}

float FAmbulanceMission::DistanceAt(float Time) const
{
    if (Time >= Duration) { return Length; }
    const float Rise = .56f * Duration;
    const float Span = Time < Rise ? Rise : Duration - Rise;
    const float X = (Time - Rise) / Span, Square = X * X;
    const float Integral = X * (1.f - Square / 3.f - Square * Square / 5.f + Square * Square * Square / 7.f);
    return std::clamp(Length * .56f + Peak * Span * Integral, 0.f, Length);
}

bool FAmbulanceMission::Travel(FAutomaton& Unit, FPoint LookAt)
{
    if (!bFlying)
    {
        auto From = Unit.Position;
        Length = 0.f;
        for (auto Point : Path) { Length += std::sqrt((Point - From).LengthSquared()); From = Point; }
        // The reference flight curve evaluates tanh at double precision before storing the float result.
        const float SpeedArgument = std::sqrt(Length * (Length + 3.f)) / 17.f;
        Peak = 54.f * static_cast<float>(std::tanh(static_cast<double>(SpeedArgument)));
        Duration = Peak > 0.f ? Length / (Peak * 64.f / 105.f) : 0.f;
        Distance = Age = 0.f;
        bFlying = true;
    }
    Age += FSportMatch::RuleSeconds;
    const float Travelled = DistanceAt(Age);
    float Budget = Travelled - Distance;
    Distance = Travelled;
    auto Position = Unit.Position, Heading = Unit.Heading;
    while (Next < Path.size())
    {
        const auto Delta = Path[Next] - Position;
        const float Segment = std::sqrt(Delta.LengthSquared());
        Heading = UnitDirection(Delta, Heading);
        if (Segment > Budget + .0001f && Age < Duration) { Position = Position + Heading * Budget; break; }
        Position = Path[Next++];
        Budget = std::max(0.f, Budget - Segment);
    }
    if (Phase != ERescuePhase::Exit && Duration - Age < .22f) { Heading = UnitDirection(LookAt - Position, Heading); }
    ServicePose(Unit, Position, Heading);
    return Next == Path.size();
}

void FAmbulanceMission::Step(FSportMatch& Match, FRescueNavigation& Routes, FAutomaton& Unit)
{
    const auto& Patient = Match.Player(Unit.Passenger);
    switch (Phase)
    {
    case ERescuePhase::Approach:
        if (Travel(Unit, Patient.Position)) { Phase = ERescuePhase::AlignPickup; }
        break;
    case ERescuePhase::AlignPickup:
    case ERescuePhase::AlignDelivery:
    {
        const bool Pickup = Phase == ERescuePhase::AlignPickup;
        const auto Aim = UnitDirection(ScanTarget(Patient) - Unit.Position, Unit.Heading);
        ServicePose(Unit, Unit.Position, Aim);
        if (Aim.Dot(Unit.Heading) > .999f && Patient.DownAge >= .39f)
        {
            Elapsed = 0.f;
            Phase = Pickup ? ERescuePhase::Pickup : ERescuePhase::Delivery;
        }
        break;
    }
    case ERescuePhase::Pickup:
        Elapsed += FSportMatch::RuleSeconds;
        Match.SetRescueTransfer(Unit.Passenger, ScanProgress());
        if (Elapsed >= ScanSeconds)
        {
            Match.RideAmbulance(Unit.Passenger, Unit.Position);
            Routes.Route(Unit.Position, Dock(Home, Unit.Position, false), Path);
            Next = 0;
            bFlying = false;
            Phase = ERescuePhase::Transport;
        }
        break;
    case ERescuePhase::Transport:
    {
        const bool Parked = Travel(Unit, Home);
        float Arrival = std::clamp(1.f - (Duration - Age) / .22f, 0.f, 1.f);
        Arrival *= Arrival * (3.f - 2.f * Arrival);
        Match.RideAmbulance(Unit.Passenger, Unit.Position.InterpolateTo(Home, Arrival));
        if (Parked) { Phase = ERescuePhase::AlignDelivery; }
        break;
    }
    case ERescuePhase::Delivery:
        Elapsed += FSportMatch::RuleSeconds;
        Match.SetRescueTransfer(Unit.Passenger, 1.f - ScanProgress());
        if (Elapsed >= ScanSeconds)
        {
            Match.Transport(Unit.Passenger, Home, true);
            ExitGate = SelectGate(Routes, Unit.Position, false);
            bFlying = false;
            Phase = ERescuePhase::Exit;
        }
        break;
    case ERescuePhase::Exit:
        if (Travel(Unit, Home)) { Unit.Health = 0; }
        break;
    }
}
}
