#include "SportMatch.h"
#include "SportCourt.h"

namespace Skirmball
{
namespace
{
float AssistRange(ECapacity Item) { return Item == ECapacity::Sniper ? 26.f : Item == ECapacity::Pistol ? 13.f : 18.f; }

FPoint MoveCursor(FPoint Origin, FPoint Point, FPoint Stick, float Reach)
{
    const float Magnitude = std::sqrt(Stick.LengthSquared());
    if (Magnitude > .14f)
    {
        const float Speed = 7.29f * (Magnitude - .14f) / (1.f - .14f);
        Point = Point + Stick * (Speed * FSportMatch::RuleSeconds / Magnitude);
    }
    const FPoint Delta = Point - Origin;
    if (Delta.LengthSquared() > Reach * Reach) { Point = Origin + Delta.Normalized() * Reach; }
    Point = FSportCourt::Clip(Point, .1f);
    const float Hit = FSportCourt::FirstShotContact(Origin, Point);
    return Hit <= 1.f ? Origin.InterpolateTo(Point, std::max(0.f, Hit - .016f)) : Point;
}
}

bool FSportMatch::TargetPoint(int Seat, int Id, FPoint& Point) const
{
    if (Id < 0) { return false; }
    if (Id < PlayerCount)
    {
        const auto& Target = Players[Id];
        Point = Target.Position;
        return Target.Team != Players[Seat].Team && !Target.IsDown() && !Target.bInLocker;
    }
    for (int I = 0; I < Robots.Count(); ++I)
    {
        const auto& Robot = Robots.Unit(I);
        if (Robot.Id == Id && Robot.Health && Robot.Role != EFleetRole::Ambulance && Robot.Role != EFleetRole::Cleaner)
        {
            Point = Robot.Position;
            return true;
        }
    }
    return false;
}

int FSportMatch::SelectTarget(int Seat, int Current, FPoint Direction, bool Redirect, float Range) const
{
    const FPoint Origin = Players[Seat].Position;
    if (FSportCourt::IsInsideCamp(Origin)) { return -1; }
    const auto Reachable = [&](FPoint Point, FPoint Axis, float Limit)
    {
        const auto Offset = Point - Origin;
        const float D = Offset.LengthSquared();
        return D >= .0001f && D <= Limit && (Axis.LengthSquared() == 0.f || Axis.Dot(Offset) >= .77f * std::sqrt(D))
            && FSportCourt::FirstShotContact(Origin, Point) > 1.f;
    };
    float Limit = Range * Range;
    FPoint Previous;
    const bool Keep = TargetPoint(Seat, Current, Previous) && Reachable(Previous, {}, Limit);
    if (Keep && !Redirect) { return Current; }
    int Best = -1;
    const auto Consider = [&](int Id, FPoint Point)
    {
        if (Id != Current && Reachable(Point, Direction, Limit))
        {
            Best = Id;
            Limit = (Point - Origin).LengthSquared();
        }
    };
    for (int Id = TeamStart(1 - Players[Seat].Team), End = Id + TeamCount(1 - Players[Seat].Team); Id < End; ++Id)
    {
        if (!Players[Id].IsDown() && !Players[Id].bInLocker) { Consider(Id, Players[Id].Position); }
    }
    if (Best >= 0)
    {
        FPoint CarrierAt;
        const int Carrier = MatchBall.Carrier;
        if (Carrier >= 0 && Carrier != Current && Carrier != Best && TargetPoint(Seat, Carrier, CarrierAt))
        {
            const float Distance = std::sqrt(Limit);
            const float CarrierRange = std::min(Range, Distance + std::min(2.f, Distance * .25f));
            if ((Players[Best].Position - CarrierAt).LengthSquared() <= 16.f && Reachable(CarrierAt, Direction, CarrierRange * CarrierRange))
            {
                return Carrier;
            }
        }
        return Best;
    }
    for (int I = 0; I < Robots.Count(); ++I)
    {
        const auto& Robot = Robots.Unit(I);
        if (Robot.Health && Robot.Role != EFleetRole::Ambulance && Robot.Role != EFleetRole::Cleaner)
        {
            Consider(Robot.Id, Robot.Position);
        }
    }
    return Best >= 0 ? Best : Keep ? Current : -1;
}

FPoint FSportMatch::ResolveAimDirection(int Seat, const FSeatCommand& Command, bool Human)
{
    auto& Player = Players[Seat];
    const auto Item = Player.Kit.Active();
    const bool Outside = !FSportCourt::IsInsideCamp(Player.Position);
    const bool Changed = Item != Player.AimTool;
    const bool Ground = Outside && (((Item == ECapacity::Grenade || Item == ECapacity::Turret) && Command.Focus >= 44)
        || (Item == ECapacity::Drone && Player.DroneMode == 1));
    if (!Player.bGroundAim || Changed)
    {
        Player.GroundPoint = Player.Position + Player.Sight * (Item == ECapacity::Grenade ? 4.59f : 3.24f);
    }
    Player.AimTool = Item;
    Player.bGroundAim = Ground;
    if (Ground)
    {
        const float Reach = Item == ECapacity::Drone ? 11.025f : Item == ECapacity::Grenade ? 9.54f : 6.75f;
        Player.GroundPoint = MoveCursor(Player.Position, Player.GroundPoint, Command.Aim, Reach);
        Player.Lock = -1;
        Player.bWeaponCursor = Player.bManualCursor = Player.bCursorHeld = false;
        return UnitDirection(Player.GroundPoint - Player.Position, Player.Sight);
    }
    const float Strength = Command.Aim.LengthSquared();
    const FPoint Direction = Strength > .025f ? Command.Aim.Normalized() : FPoint{};
    const bool Assisted = Command.Focus >= 248;
    const bool Correctable = Human && Assisted && Outside && (Item == ECapacity::Rifle || Item == ECapacity::Sniper);
    const bool Redirect = !Correctable && Assisted && !Player.bAimFlick && Strength > .68f * .68f;
    Player.bAimFlick = Assisted && (Redirect || (Player.bAimFlick && Strength > .35f * .35f));
    if (!Correctable || Changed) { Player.bWeaponCursor = Player.bManualCursor = Player.bCursorHeld = false; }
    Player.Lock = Assisted && !Player.bManualCursor ? SelectTarget(Seat, Player.Lock, Direction, Redirect, AssistRange(Item)) : -1;
    FPoint Target;
    const bool Locked = TargetPoint(Seat, Player.Lock, Target);
    if (Correctable)
    {
        const bool Neutral = Strength <= .14f * .14f;
        if (!Player.bCursorHeld)
        {
            Player.bCursorHeld = true;
            Player.bCursorReady = Neutral;
            Player.WeaponCursor = Player.Position + (Neutral ? Player.Sight : Direction) * 4.59f;
        }
        else if (Neutral) { Player.bCursorReady = true; }
        if (Locked)
        {
            if (Player.bWeaponCursor) { Player.bCursorReady = Neutral; }
            Player.WeaponCursor = Target;
            Player.bManualCursor = Player.bCursorReady && Strength >= .32f * .32f;
        }
        Player.bWeaponCursor = !Locked || Player.bManualCursor;
        if (Player.bWeaponCursor)
        {
            Player.Lock = -1;
            Player.WeaponCursor = MoveCursor(Player.Position, Player.WeaponCursor, Command.Aim, AssistRange(Item));
            return UnitDirection(Player.WeaponCursor - Player.Position, Player.Sight);
        }
    }
    if (Locked) { return UnitDirection(Target - Player.Position, Player.Sight); }
    return Strength > .025f ? Direction : Player.Sight;
}
}
