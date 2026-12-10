#include "PersonalCapacity.h"

namespace Skirmball
{
void FPersonalCapacity::Advance(float Seconds, bool OnCourt, int& Health)
{
    if (BoostSeconds > 0.f)
    {
        BoostSeconds = std::max(0.f, BoostSeconds - Seconds);
        if (BoostSeconds == 0.f) { BoostRecharge = 10.f; }
    }
    else { BoostRecharge = std::max(0.f, BoostRecharge - Seconds); }
    Deflection = std::max(0.f, Deflection - Seconds * 3.f);
    ShieldModule.Step(Seconds);
    ReflectorModule.Step(Seconds);
    if (!OnCourt) { return; }
    HealMount = std::clamp(HealMount + (Healing ? Seconds : -Seconds) / .23f, 0.f, 1.f);
    if (Healing)
    {
        HealAge += Seconds * 4.5f;
        const int Points = std::min({static_cast<int>(HealAge), HealRemaining, MaximumHealth - Health});
        HealAge -= Points;
        HealRemaining -= Points;
        Health += Points;
        Healing = Health < MaximumHealth && HealRemaining > 0;
    }
}

void FPersonalCapacity::Toggle(ECapacity Selected, int Health)
{
    switch (Selected)
    {
        case ECapacity::Heal:
            Healing = !Healing && Health < MaximumHealth && HealRemaining > 0;
            HealAge = 0.f;
            break;
        case ECapacity::Boost:
            if (BoostSeconds <= 0.f && BoostRecharge <= 0.f) { BoostSeconds = 5.f; }
            break;
        case ECapacity::Shield: ShieldModule.Toggle(); break;
        case ECapacity::Reflector: ReflectorModule.Toggle(); break;
        default: break;
    }
}

void FPersonalCapacity::Recover()
{
    *this = FPersonalCapacity{};
}

int FPersonalCapacity::Absorb(int Damage, bool FacingReflector)
{
    int Remaining = FacingReflector ? ReflectorModule.Absorb(Damage) : Damage;
    Remaining = ShieldModule.Absorb(Remaining);
    if (Remaining < Damage) { Deflection = 1.f; }
    return Remaining;
}
}
