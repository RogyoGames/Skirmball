#include "SportMatch.h"
#include "SportCourt.h"

namespace Skirmball
{
void FSportMatch::RemoveEmitter(int Index)
{
    std::move(Emitters.begin() + Index + 1, Emitters.begin() + EmitterCount, Emitters.begin() + Index);
    --EmitterCount;
}

void FSportMatch::UseEmitter(int Seat, const FSeatCommand&, bool FireEdge)
{
    auto& Player = Players[Seat];
    if (!FireEdge || Player.WeaponAge < .42f || (Player.Cover >= 0 && !Player.bPeeking)
        || FSportCourt::IsInsideCamp(Player.Position)) { return; }
    const bool Mobile = Player.Kit.Active() == ECapacity::Drone;
    int Existing = EmitterCount - 1;
    while (Existing >= 0 && (Emitters[Existing].Owner != Seat || Emitters[Existing].bMobile != Mobile)) { --Existing; }
    if (Mobile && Player.DroneMode == 2 && Existing < 0) { return; }
    const FPoint Target = Player.bGroundAim ? Player.GroundPoint : Player.Position + Player.Sight * (Mobile ? 1.6f : 3.65f);
    if (FSportCourt::FirstShotContact(Player.Position, Target) <= 1.f) { return; }
    if (Existing < 0 || !Mobile)
    {
        if (Existing >= 0 && !Emitters[Existing].IsDeployed()) { RemoveEmitter(Existing); }
        if (EmitterCount >= static_cast<int>(Emitters.size())) { return; }
        Existing = EmitterCount++;
        auto& Unit = Emitters[Existing];
        Unit = {};
        Unit.Owner = Seat;
        Unit.bMobile = Mobile;
        ResolveChallengerSockets(Seat);
        Unit.PreviousPosition = Unit.Position = Player.DeploymentHand(SimulationSeconds);
    }
    auto& Unit = Emitters[Existing];
    Unit.bOffensive = !Mobile || Player.DroneMode == 1;
    Unit.bRecalling = Mobile && Player.DroneMode == 2;
    if (Unit.bOffensive) { Unit.Order = Target; }
    Player.WeaponAge = 0.f;
    Player.LastDischarge = Player.Kit.Active();
    Player.WeaponTick = TickNumber;
}

void FSportMatch::AdvanceEmitters()
{
    for (int I = EmitterCount - 1; I >= 0; --I)
    {
        auto& Unit = Emitters[I];
        const auto& Owner = Players[Unit.Owner];
        if (Owner.IsDown() || (Owner.bInLocker && !Unit.bReleased) || (!Unit.bMobile && Unit.Age > 14.f))
        {
            RemoveEmitter(I);
            continue;
        }
        Unit.PreviousPosition = Unit.Position;
        Unit.PreviousFlight = Unit.Flight;
        Unit.Cooldown -= RuleSeconds;
        Unit.Age += RuleSeconds;
        const FPoint Follow = Owner.Position + FPoint{Owner.Facing.Y, -Owner.Facing.X} * 1.44f + Owner.Facing * .225f;
        const FPoint Target = Unit.bOffensive ? Unit.Order : Unit.bRecalling ? Owner.Position : Owner.bInLocker ? Unit.Position : Follow;
        if (!Unit.bReleased)
        {
            ResolveChallengerSockets(Unit.Owner);
            Unit.Position = Owner.DeploymentHand(SimulationSeconds);
            if (Unit.Age < (Unit.bMobile ? .10f : .155f)) { continue; }
            Unit.bReleased = true;
            Unit.Launch = Unit.Position;
            Unit.Landing = Target;
            const float Hit = FSportCourt::FirstShotContact(Unit.Launch, Target);
            if (Hit <= 1.f) { Unit.Landing = Unit.Launch.InterpolateTo(Target, std::max(0.f, Hit - .015f)); }
            const auto Travel = Unit.Landing - Unit.Launch;
            Unit.FlightSeconds = .23f + std::sqrt(Travel.LengthSquared()) / 19.35f;
            Unit.Heading = UnitDirection(Travel, Owner.Sight);
        }
        if (Unit.Flight < 1.f)
        {
            Unit.Flight = std::min(1.f, Unit.Flight + RuleSeconds / Unit.FlightSeconds);
            Unit.Position = Unit.Launch.InterpolateTo(Unit.Landing, Unit.Flight);
            if (Unit.IsDeployed() && !Unit.bMobile)
            {
                const int Seat = Unit.Owner;
                for (int Old = I - 1; Old >= 0; --Old)
                {
                    if (Emitters[Old].Owner == Seat && !Emitters[Old].bMobile) { RemoveEmitter(Old); --I; }
                }
            }
            continue;
        }
        Unit.DeployAge += RuleSeconds;
        if (Unit.bMobile) { Unit.Position = Unit.Position.InterpolateTo(Target, 4.f * RuleSeconds); }
        if (Unit.bRecalling && (Unit.Position - Owner.Position).LengthSquared() < .10f) { RemoveEmitter(I); continue; }
        if (Unit.bRecalling || Unit.DeployAge < .48f || Unit.Cooldown > 0.f || FSportCourt::IsInsideCamp(Unit.Position)) { continue; }
        FPoint Enemy;
        if (ClosestEnemy(Owner.Team, Unit.Position, 10.f, Enemy) < 0 || FSportCourt::Blocked(Unit.Position, Enemy)) { continue; }
        const auto Heading = UnitDirection(Enemy - Unit.Position, {1, 0});
        Fire(Unit.Position, Heading * 13.f, Owner.Team, .85f, Unit.bMobile ? 5 : 8, .14f, -1, Unit.Owner);
        Unit.Heading = Heading;
        Unit.Cooldown = .70f;
    }
}
}
