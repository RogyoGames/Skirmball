#pragma once
#include "ArenaGeometry.h"
#include <array>
#include <cstdint>

namespace Skirmball
{
enum class ECapacity : uint8_t { Rifle, Grenade, Turret, Pistol, Drone, Shield, Reflector, Heal, Boost, Sniper };

class FLoadout
{
public:
    ECapacity Active() const { return Items[Selected]; }
    void Cycle(int Direction);
    bool Buy(ECapacity Offer);
    int Credits() const { return Money; }
private:
    std::array<ECapacity, 10> Items {ECapacity::Rifle, ECapacity::Grenade, ECapacity::Heal};
    int Count = 3;
    int Selected = 0;
    int Money = 12;
};

class FLockerRoom
{
public:
    explicit FLockerRoom(int TeamSize = 2) : Size(TeamSize) {}
    float Width() const { return Size <= 2 ? 15.84f : 22.5f; }
    float Height() const { return Size <= 2 ? 12.33f : 15.975f; }
    FPoint Walk(FPoint Position) const;
    FPoint Station(int Index) const;
    bool Buy(int Owner, FPoint Position, FLoadout& Kit);
    uint8_t SoldMask() const { return Sold; }
    void Refresh() { ++Rotation; Sold = 0; }
private:
    int Size;
    int Rotation = 0;
    uint8_t Sold = 0;
};
}
