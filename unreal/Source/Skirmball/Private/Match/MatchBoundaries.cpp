#include "SportMatch.h"
#include "MatchMath.h"
#include "SportCourt.h"
#include <limits>

namespace Skirmball
{
bool FSportMatch::ReturnPropulsorsOpen() const
{
    return !IsFinished() && ((DeliveringBall() && RestartPickupTeam >= 0) || MatchBall.PickupTeam >= 0);
}

void FSportMatch::RecordReturnPropulsorSeats()
{
    ReturnPropulsorSeats = 0;
    for (int Seat = 0; Seat < PlayerCount; ++Seat)
    {
        const auto& Player = Players[Seat];
        if (!Player.IsDown() && !Player.bInLocker &&
            Player.Position.X * FSportCourt::ReturnPropulsorDirection(Player.Team) < 0.f)
        {
            ReturnPropulsorSeats |= 1u << Seat;
        }
    }
}

void FSportMatch::TryReturnPropulsor(int Seat, FPoint Move)
{
    auto& Player = Players[Seat];
    const auto SeatBit = 1u << Seat;
    if (!(ReturnPropulsorSeats & SeatBit) || !ReturnPropulsorsOpen() || MatchBall.Carrier == Seat ||
        Player.Cover >= 0 || Player.Recoil.Remaining > 0.f)
    {
        return;
    }
    const float Direction = FSportCourt::ReturnPropulsorDirection(Player.Team);
    if (Move.X * Direction <= 0.f)
    {
        return;
    }
    const float Contact = FSportCourt::FirstReturnPropulsorEntry(Player.Previous, Player.Position, Player.Team);
    if (Contact > 1.f)
    {
        return;
    }

    const FPoint Entry = Player.Previous.InterpolateTo(Player.Position, Contact);
    const float Radius = FSportCourt::RestartRadius();
    const float Exit =
        Direction * (std::sqrt(Radius * Radius - Entry.Y * Entry.Y) + FSportCourt::ReturnPropulsorExitClearance);
    ReturnPropulsorSeats &= ~SeatBit;
    Player.Position = Entry;
    Player.CentreJump = {static_cast<int16_t>(std::lround(Exit * 100.f)), FCentreJump::Duration};
    Player.DashSeconds = 0.f;
    Player.bAdvancedByDash = false;
    Player.Velocity = {};
}

void FSportMatch::EnforceRestartCircle(FChallenger& Player)
{
    if (Player.CentreJump.StepsLeft > 0)
    {
        return;
    }
    const bool Blocked = DeliveringBall() || (MatchBall.PickupTeam >= 0 && MatchBall.PickupTeam != Player.Team);
    auto& Recoil = Player.Recoil;
    if (Player.IsDown() || Player.bInLocker || !Blocked)
    {
        if (Recoil.Remaining > 0.f && Recoil.Boundary == ECourtBoundary::Centre)
        {
            Recoil.Remaining = 0.f;
            Recoil.TrailUntil = SimulationSeconds + .14f;
            Player.Velocity = {};
        }
        return;
    }
    const float Radius = FSportCourt::RestartRadius();
    if (Recoil.Remaining > 0.f || Player.Position.LengthSquared() >= Radius * Radius) { return; }
    const FPoint Outward = UnitDirection(Player.Position, {Player.Team == 0 ? -1.f : 1.f, 0.f});
    Player.Repel(Outward * Radius, Outward, SimulationSeconds, ECourtBoundary::Centre);
}

void FSportMatch::EnforceGoalArea(int Seat)
{
    auto& Player = Players[Seat];
    if (Player.IsDown() || Player.bInLocker || Player.Recoil.Remaining > 0.f) { return; }
    const float Sign = Player.Team == 0 ? 1.f : -1.f;
    const FPoint Centre {Sign * FSportCourt::AreaCentreX(), 0.f};
    const auto Offset = Player.Position - Centre;
    const float Radius = FSportCourt::AreaRadius();
    if (Offset.X * Sign > 0.f || Offset.LengthSquared() >= Radius * Radius)
    {
        FPoint Edge, Normal;
        if (FSportCourt::EnemyCampEdge(Player.Position, Player.Previous, Sign, Edge, Normal))
        {
            Player.Repel(Edge, Normal, SimulationSeconds, ECourtBoundary::CampLine);
        }
        return;
    }
    const auto Previous = Player.Previous - Centre;
    FPoint Outward = UnitDirection(Offset, {-Sign, 0.f});
    FPoint Edge = Centre + Outward * Radius;
    if (Previous.X * Sign > 0.f)
    {
        const auto Chord = Previous.InterpolateTo(Offset, Previous.X / (Previous.X - Offset.X));
        if (std::abs(Chord.Y) <= Radius)
        {
            Outward = {Sign, 0.f};
            Edge = Centre + Chord;
        }
    }
    else if (Previous.LengthSquared() >= Radius * Radius)
    {
        float Hit;
        if (FirstContact(Previous, Offset, {}, {}, Radius, Hit))
        {
            Outward = Previous.InterpolateTo(Offset, Hit).Normalized();
            Edge = Centre + Outward * Radius;
        }
    }
    if (MatchBall.Carrier == Seat) { EjectCarrier(Seat, Edge, EjectionLanding(Edge, Sign)); }
    Player.Repel(Edge, Outward, SimulationSeconds, ECourtBoundary::GoalArea);
}

FPoint FSportMatch::EjectionLanding(FPoint Edge, float AttackSide)
{
    FPoint Best;
    float BestClearance = -1.f;
    const float PitchLength = 2.f * FSportCourt::GoalLine();
    const float GoalBuffer = FSportCourt::AreaRadius() + 2.f;
    for (int I = 0; I < 32; ++I)
    {
        const float Angle = (static_cast<float>(RefereeRandom.Fraction()) - .5f) * 2.5f;
        const float Distance = PitchLength * (2.f + static_cast<float>(RefereeRandom.Fraction())) / 6.f;
        const auto Candidate = Edge + FPoint{-AttackSide * MatchMath::Cos(Angle), MatchMath::Sin(Angle)} * Distance;
        const FPoint Goal {std::copysign(FSportCourt::AreaCentreX(), Candidate.X), 0.f};
        if ((FSportCourt::Constrain(Candidate, 2.f) - Candidate).LengthSquared() > 0.f ||
            FSportCourt::IsInsideCamp(Candidate) || (Candidate - Goal).LengthSquared() < GoalBuffer * GoalBuffer) { continue; }
        float Clearance = std::numeric_limits<float>::max();
        for (int J = 0; J < PlayerCount; ++J)
        {
            const auto& Other = Players[J];
            if (!Other.IsDown() && !Other.bInLocker)
            {
                Clearance = std::min(Clearance, (Other.Position - Candidate).LengthSquared());
            }
        }
        if (Clearance >= 36.f) { return Candidate; }
        if (Clearance > BestClearance) { Best = Candidate; BestClearance = Clearance; }
    }
    return Best;
}

void FSportMatch::EjectCarrier(int Seat, FPoint Edge, FPoint Landing)
{
    auto& Ball = MatchBall;
    Ball = {};
    Ball.Thrower = Seat;
    Ball.LaunchTick = TickNumber;
    Ball.FlightAge = 0.f;
    Ball.FlightKind = FBall::Ejection;
    Ball.Position = Edge;
    Ball.FlightStart = Edge;
    Ball.FlightEnd = Landing;
    Ball.Travel = Landing - Edge;
    const float Distance = std::sqrt(Ball.Travel.LengthSquared());
    Ball.FlightDuration = Ball.FlightSeconds = Distance / 17.f;
    Ball.Peak = std::min(8.f, Distance * .24f);
    Ball.Velocity = Ball.Travel / Ball.FlightDuration;
    Ball.OrientationRadians = MatchMath::Atan2(Ball.Velocity.Y, Ball.Velocity.X);
    Ball.SpinRadiansPerSecond = 3.6f;
}
}
