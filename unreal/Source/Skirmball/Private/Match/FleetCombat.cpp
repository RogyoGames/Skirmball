#include "StadiumFleet.h"
#include "MatchMath.h"
#include "SportCourt.h"
#include "SportMatch.h"
#include <limits>

namespace Skirmball
{
namespace
{
constexpr float WindupSeconds = .54f;
constexpr float WeaponStepSeconds = FSportMatch::RuleSeconds;
constexpr float Pi = 3.14159265359f;
FPoint GunRight(FPoint V) { return {V.Y, -V.X}; }

bool Available(const FChallenger& P)
{
    return !P.IsDown() && !P.bInLocker && !FSportCourt::IsInsideCamp(P.Position);
}

void FireRound(FSportMatch& Match, const FAutomaton& Unit, FPoint Axis)
{
    if (FSportCourt::IsInsideCamp(Unit.Position)) { return; }
    const bool Heavy = Unit.Role == EFleetRole::Heavy, Fan = Unit.Role == EFleetRole::Diffuser;
    const auto Offset = Heavy ? Unit.Heading * (13.f/128) + Axis * (191.f/128) + GunRight(Axis) * ((Unit.AttackCount % 2 ? -41.f : 41.f)/128) :
                        Fan ? Axis * (137.f/128) : Axis * (72.f/128) + GunRight(Axis) * (12.f/128);
    const float Contact = FSportCourt::FirstShotContact(Unit.Position, Unit.Position + Offset);
    const auto Muzzle = Unit.Position + Offset * std::min(Contact, 1.f);
    const float Speed = .045f * (Heavy ? 101.f : Fan ? 74.f : 137.f);
    const float Radius = .045f * (Heavy ? 5.8f : Fan ? 4.7f : 2.9f);
    Match.Fire(Muzzle, Axis * Speed, -1, FStadiumFleet::RoundRange / Speed, Fan ? 4 : 3, Radius, -1, -1, Contact <= 1.f);
}

void AdvanceSalvo(FSportMatch& Match, FAutomaton& Unit)
{
    const int Shot = Unit.NextSalvoShot;
    if (Shot >= Unit.SalvoCount || Unit.ActionAge < Shot * (22.f/120)) { return; }
    const int Port = Unit.SalvoCount == 1 ? int((Unit.AttackCount - 1) % 3) : Shot % 3;
    const float Angle = Unit.SalvoRotation + Shot * Pi * .4f;
    const auto Target = Unit.SalvoTarget + (Shot ? FPoint{MatchMath::Cos(Angle), MatchMath::Sin(Angle)} * 2.025f : FPoint{});
    const auto Launch = Unit.SalvoLaunch + Unit.SalvoAxis * (99.55f/128) + GunRight(Unit.SalvoAxis) * ((Port-1) * 39.11f/128);
    Match.WarnArtillery(Launch, Target, Port);
    ++Unit.NextSalvoShot;
}

void GuardLane(FSportMatch& Match, FAutomaton& Unit, FPoint Aim, FPoint Target, float Distance)
{
    const bool Raise = Distance < 10.f && !FSportCourt::Blocked(Unit.Position, Target);
    Unit.Guard = std::clamp(Unit.Guard + (Raise ? WeaponStepSeconds : -WeaponStepSeconds) / 2.2f, 0.f, 1.f);
    if (Distance > 3.5f) { Unit.Drive(Aim, 1.9f * (1.f - .63f * Unit.Guard)); }
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        const auto& P = Match.Player(I);
        const auto Gap = P.Position - Unit.Position;
        if (Available(P) && Gap.LengthSquared() < 1.9f) { Match.PushPlayer(I, UnitDirection(Gap, Unit.Heading) * (WeaponStepSeconds * 5.f)); }
    }
}
}

void FStadiumFleet::Engage(FSportMatch& Match, FAutomaton& Unit)
{
    if (Level == EAiLevel::Inactive) { return; }
    if (Unit.TargetSeat >= 0 && !Available(Match.Player(Unit.TargetSeat)))
    {
        Unit.Warning = 0.f;
        Unit.WeaponRemaining = std::max(Unit.WeaponRemaining, WindupSeconds);
        Unit.NextSalvoShot = Unit.SalvoCount;
        Unit.TargetSeat = -1;
    }
    if (Unit.Role == EFleetRole::Artillery) { AdvanceSalvo(Match, Unit); }
    int Closest = -1;
    float Best = std::numeric_limits<float>::max();
    for (int Seat = 0; Seat < Match.NumPlayers(); ++Seat)
    {
        const auto& P = Match.Player(Seat);
        const float D = (P.Position - Unit.Position).LengthSquared();
        if (Available(P) && D < Best) { Closest = Seat; Best = D; }
    }
    if (Closest < 0) { Unit.Warning = 0.f; return; }
    Unit.TargetSeat = Closest;
    const auto& Target = Match.Player(Closest);
    const auto Aim = FSportCourt::OutsideCamps(Target.Position + Target.Velocity * (Level == EAiLevel::High ? .24f : 0.f), .05f);
    if (Unit.Warning <= 0.f) { Unit.Track(Aim); }
    const float Distance = std::sqrt(Best);
    const float Interval = Level == EAiLevel::Low ? 1.8f : Level == EAiLevel::High ? .72f : 1.f;
    if (Unit.Role == EFleetRole::Barricade) { GuardLane(Match, Unit, Aim, Target.Position, Distance); return; }
    if (Unit.Role == EFleetRole::Epicentre)
    {
        if (Distance > 3.f && Unit.ActionAge >= 170.f / 60) { Unit.Drive(Aim, 2.1f); }
        if (Unit.ActionAge > 3.1f * Interval && Distance < 5.6f)
        {
            ++Unit.AttackCount;
            Unit.ActionAge = 0.f;
            Match.Warn(Unit.Position, 5.2f, 102.f/60, -1);
        }
        return;
    }
    const bool Rapid = Unit.Role == EFleetRole::Rapid;
    const float Range = Rapid ? 7.f : Unit.Role == EFleetRole::Artillery ? 13.68f : 10.f;
    const FPoint Direction = UnitDirection(Aim - Unit.Position, Unit.Heading);
    if (Unit.WeaponRemaining < 0.f) { Unit.WeaponRemaining = 1.55f + Unit.Id % 4 * .35f; }
    if (Unit.Warning == 0.f && Rapid && Distance < Range && Distance > .01f)
    {
        const float Side = MatchMath::Sin(Unit.Age * .78f + Unit.Id) >= 0.f ? 1.f : -1.f;
        Unit.Drive(Unit.Position + Direction * (Distance - Range * .7f) + GunRight(Direction) * (Side * 2.2f), 2.6f);
    }
    else if (Unit.Warning == 0.f && Distance > Range * .78f) { Unit.Drive(Aim, Rapid ? 4.3f : 1.75f); }
    const bool Aligned = (!Rapid && Unit.Role != EFleetRole::Heavy) || Unit.Aim.Dot(Direction) >= .9872f;
    if (Distance > Range || (Unit.Warning == 0.f && !Aligned) || FSportCourt::IsInsideCamp(Unit.Position))
    {
        Unit.WeaponRemaining = std::max(Unit.WeaponRemaining, WindupSeconds + .02f);
        Unit.Warning = 0.f;
        return;
    }
    Unit.WeaponRemaining -= WeaponStepSeconds;
    Unit.Warning = std::clamp(1.f - Unit.WeaponRemaining / WindupSeconds, 0.f, 1.f);
    if (Unit.WeaponRemaining > 0.f) { return; }
    Unit.Warning = Unit.ActionAge = 0.f;
    ++Unit.AttackCount;
    float Recovery = Rapid ? 2.1f : 3.f;
    if (Unit.Role == EFleetRole::Artillery)
    {
        Unit.SalvoCount = Distance < 4.725f ? 1 : (Composition.Mode() == EFleetMode::Reinforced || Level == EAiLevel::High) ? 6 : 3;
        Unit.SalvoTarget = FSportCourt::OutsideCamps(Target.Position + Target.Velocity * .19f, .05f);
        Unit.SalvoRotation = (Unit.AttackCount - 1) * .71f + Match.ElapsedSeconds() * .43f;
        Unit.SalvoLaunch = Unit.Position;
        Unit.SalvoAxis = Unit.Aim;
        Unit.NextSalvoShot = 0;
        AdvanceSalvo(Match, Unit);
        Recovery = Unit.SalvoCount == 1 ? 2.25f : 5.4f;
    }
    else if (Unit.Role == EFleetRole::Diffuser)
    {
        const float Heading = MatchMath::Atan2(Unit.Aim.Y, Unit.Aim.X);
        for (int Shot = 0; Shot < 9; ++Shot)
        {
            const float Angle = Shot * Pi * 2.f/9 + Heading;
            FireRound(Match, Unit, {MatchMath::Cos(Angle), MatchMath::Sin(Angle)});
        }
        Recovery = 3.65f;
    }
    else { FireRound(Match, Unit, Unit.Aim); }
    Unit.WeaponRemaining = Recovery * Interval;
}

void FStadiumFleet::AdvanceCarrier(FAutomaton& Carrier)
{
    if (!Carrier.bReturning && Carrier.Deliveries < 2 && Carrier.FieldAge() >= 3.58f + Carrier.Deliveries * .17f)
    {
        for (int Bay = 0; Bay < 2 && Used < Capacity; ++Bay)
        {
            if (Composition.Mode() == EFleetMode::Custom && Present[1] >= Composition.Target(1)) { break; }
            const auto Drop = Carrier.Position + GunRight(Carrier.Heading) * ((Bay - .5f) * 2.8f) + Carrier.Heading * ((Carrier.Deliveries - .5f) * 1.8f);
            SpawnAt(EFleetRole::Rapid, -1, Carrier.Gate, FSportCourt::OutsideCamps(Drop,.85f), Carrier.Heading);
        }
        ++Carrier.Deliveries;
    }
    if (Carrier.FieldAge() >= 3.93f) { Carrier.bReturning = true; }
    if (!Carrier.bReturning) { return; }
    const auto Exit = FSportCourt::TunnelEnd(Carrier.Gate);
    Carrier.Drive(Exit, 6.f, true);
    GateUntil[Carrier.Gate] = Time + 1.f;
    if ((Carrier.Position - Exit).LengthSquared() < .16f) { Carrier.Health = 0; }
}
}
