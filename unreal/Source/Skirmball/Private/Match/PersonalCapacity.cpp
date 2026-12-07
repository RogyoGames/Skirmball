#include "PersonalCapacity.h"

namespace Skirmball
{
void FPersonalCapacity::Advance(float Seconds, bool OnCourt, int& Health)
{
    BoostSeconds = std::max(0.f, BoostSeconds - Seconds);
    Deflection = std::max(0.f, Deflection - Seconds * 3.f);
    ShieldLife -= Seconds;
    ReflectorLife -= Seconds;
    if (ShieldLife <= 0.f) { Shield = 0; }
    if (ReflectorLife <= 0.f) { Reflector = 0; }
    if (OnCourt && Healing)
    {
        HealAge += Seconds;
        if (HealAge >= 2.4f)
        {
            Health = std::min(6, Health + 1);
            HealAge = 0;
        }
    }
}

void FPersonalCapacity::Toggle(ECapacity Selected)
{
    switch (Selected)
    {
        case ECapacity::Heal:
            Healing = !Healing;
            break;
        case ECapacity::Boost:
            if (BoostSeconds <= 0) { BoostSeconds = 5.f; }
            break;
        case ECapacity::Shield:
            Shield = Shield ? 0 : 8;
            ShieldLife = 16.f;
            break;
        case ECapacity::Reflector:
            Reflector = Reflector ? 0 : 6;
            ReflectorLife = 13.f;
            break;
        default:
            break;
    }
}

void FPersonalCapacity::Recover()
{
    BoostSeconds = 0;
    Shield = 0;
    Reflector = 0;
}

bool FPersonalCapacity::Absorb(int Damage)
{
    if (Reflector > 0) { Reflector = std::max(0,Reflector-Damage); }
    else if (Shield > 0) { Shield = std::max(0,Shield-Damage); }
    else { return false; }
    Deflection = 1.f;
    return true;
}
}
