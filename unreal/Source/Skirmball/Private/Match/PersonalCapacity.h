#pragma once
#include "LockerRoom.h"
#include "DefensiveField.h"

namespace Skirmball
{
struct FPersonalCapacity
{
    bool Healing = false;
    float BoostSeconds = 0;
    float HealMount = 0.f;
    static constexpr int MaximumHealth = 150;
    static constexpr int HealCapacity = 90;
    int HealRemaining = HealCapacity;
    int Shield() const { return ShieldModule.Available(); }
    int Reflector() const { return ReflectorModule.Available(); }
    float FieldReserve(ECapacity Selected) const { return (Selected == ECapacity::Reflector ? ReflectorModule : ShieldModule).Reserve(); }
    float Deflection = 0;

    void Advance(float Seconds, bool OnCourt, int& Health);
    void Toggle(ECapacity Selected, int Health);
    void Recover();
    int Absorb(int Damage, bool FacingReflector);

private:
    float HealAge = 0;
    float BoostRecharge = 0.f;
    FDefensiveField ShieldModule {90, 14.f};
    FDefensiveField ReflectorModule {60, 12.f};
};
}
