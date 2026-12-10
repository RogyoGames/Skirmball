#pragma once

#include "LockerRoom.h"

namespace Skirmball
{
struct FWeaponKey
{
    float Seconds, Side, Forward, Angle;
};

struct FWeaponDefinition
{
    float Interval, Speed, Range;
    FPoint Grip, Muzzle;
    const FWeaponKey* Keys;
    int KeyCount, Style;

    static const FWeaponDefinition* For(ECapacity Item);
    void Barrel(FPoint Position, FPoint Sight, float ActionAge, FPoint& Origin, FPoint& Direction) const;
};
}
