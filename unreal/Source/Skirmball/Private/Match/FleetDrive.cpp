#include "StadiumFleet.h"
#include "MatchMath.h"
#include "SportCourt.h"
#include "SportMatch.h"

namespace Skirmball
{
void FAutomaton::Drive(FPoint Target, float Speed, bool bFlying)
{
    const FPoint Delta = Target - Position;
    constexpr float Dt = FSportMatch::RuleSeconds;
    bDirected = true;
    const auto Direction = UnitDirection(Delta, Heading);
    const float Distance = std::sqrt(Delta.LengthSquared());
    const bool Tracked = Role == EFleetRole::Heavy || Role == EFleetRole::Barricade;
    const float Rate = Tracked ? 1.65f : 4.8f;
    const float Error = MatchMath::Atan2(Heading.X*Direction.Y-Heading.Y*Direction.X, Heading.Dot(Direction));
    const float DesiredTurn = Distance > .02f && Speed > 0.f ? std::clamp(Error * 4.f, -Rate, Rate) : 0.f;
    RotationSpeed += std::clamp(DesiredTurn - RotationSpeed, -Dt * Rate * 4.f, Dt * Rate * 4.f);
    Turn = RotationSpeed * Dt;
    const float C = MatchMath::Cos(Turn), S = MatchMath::Sin(Turn);
    Heading = {Heading.X*C - Heading.Y*S, Heading.X*S + Heading.Y*C};
    const float Alignment = Tracked ? std::clamp((Heading.Dot(Direction) - .45f) / .55f, 0.f, 1.f) : 1.f;
    const float Acceleration = bFlying || IsService() ? 26.f : Tracked ? 3.5f : 11.f;
    const float Approach = std::min(Speed, std::sqrt(2.f * Acceleration * Distance));
    const auto Desired = (Tracked ? Heading : Direction) * (Alignment * Approach);
    const auto Change = Desired - Velocity;
    const float Difference = std::sqrt(Change.LengthSquared());
    Velocity = Difference <= Acceleration * Dt ? Desired : Velocity + Change * (Acceleration * Dt / Difference);
    const auto Next = Position + Velocity * Dt;
    const auto Previous = Position;
    Position = FSportCourt::OutsideCamps(bFlying ? Next : FSportCourt::Constrain(Next,.57f), .85f, bFlying);
    const auto Step = Position - Previous;
    Travel += std::sqrt(Step.LengthSquared());
    const float Forward = Step.Dot(Heading);
    LeftTrack += Forward - Turn * (136.f / 128.f);
    RightTrack += Forward + Turn * (136.f / 128.f);
}

void FAutomaton::Track(FPoint Target)
{
    const float Limit = (Role == EFleetRole::Heavy ? 2.85f : 5.1f) * FSportMatch::RuleSeconds;
    const auto Axis = UnitDirection(Target - Position, Aim);
    const float Angle = std::clamp(MatchMath::Atan2(Aim.X * Axis.Y - Aim.Y * Axis.X, Aim.Dot(Axis)), -Limit, Limit);
    const float C = MatchMath::Cos(Angle), S = MatchMath::Sin(Angle);
    Aim = {Aim.X * C - Aim.Y * S, Aim.X * S + Aim.Y * C};
}
}
