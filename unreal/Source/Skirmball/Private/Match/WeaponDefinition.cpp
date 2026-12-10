#include "WeaponDefinition.h"
#include "MatchMath.h"

namespace Skirmball
{
namespace
{
#include "WeaponData.inl"
constexpr float DrawingMeters = .0369f;
}

const FWeaponDefinition* FWeaponDefinition::For(ECapacity Item)
{
    switch (Item)
    {
        case ECapacity::Rifle: return &Rifle;
        case ECapacity::Grenade: return &Grenade;
        case ECapacity::Sniper: return &Sniper;
        case ECapacity::Pistol: return &Pistol;
        default: return nullptr;
    }
}

void FWeaponDefinition::Barrel(FPoint Position, FPoint Sight, float Age, FPoint& Origin, FPoint& Direction) const
{
    FPoint Offset = Grip * DrawingMeters;
    float Angle = 0.f;
    if (Age >= 0.f && Age <= Keys[KeyCount - 1].Seconds)
    {
        for (int I = 1; I < KeyCount; ++I)
        {
            const auto& A = Keys[I-1];
            const auto& B = Keys[I];
            if (Age > B.Seconds) { continue; }
            const float Fraction = (Age - A.Seconds) / (B.Seconds - A.Seconds);
            const float T = Fraction * Fraction * (3.f - 2.f * Fraction);
            Offset.X += (A.Side + (B.Side - A.Side) * T) * DrawingMeters;
            Offset.Y += (A.Forward + (B.Forward - A.Forward) * T) * DrawingMeters;
            Angle = -(A.Angle + (B.Angle - A.Angle) * T);
            break;
        }
    }
    const FPoint Right {Sight.Y, -Sight.X};
    const FPoint Hand = Position + (Right * Offset.X + Sight * Offset.Y);
    const float Cos = MatchMath::Cos(Angle);
    const float Sin = MatchMath::Sin(Angle);
    Direction = {Sight.X * Cos - Sight.Y * Sin, Sight.X * Sin + Sight.Y * Cos};
    const FPoint BarrelOffset = Muzzle * DrawingMeters;
    Origin = Hand + FPoint{Direction.Y, -Direction.X} * BarrelOffset.X + Direction * BarrelOffset.Y;
}
}
