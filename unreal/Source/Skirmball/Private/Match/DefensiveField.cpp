#include "DefensiveField.h"
#include <algorithm>

namespace Skirmball
{
FDefensiveField::FDefensiveField(int InCapacity, float InDuration)
    : Capacity(InCapacity), Charge(InCapacity), DurationSeconds(InDuration), ActiveSecondsLeft(InDuration) {}

void FDefensiveField::Reset()
{
    Charge = Capacity;
    ActiveSecondsLeft = DurationSeconds;
    CooldownSeconds = 0.f;
    bActive = false;
}

void FDefensiveField::Toggle()
{
    if (CooldownSeconds <= 0.f) { bActive = !bActive; }
}

void FDefensiveField::Exhaust()
{
    bActive = false;
    CooldownSeconds = 8.f;
}

void FDefensiveField::Step(float Seconds)
{
    if (bActive)
    {
        ActiveSecondsLeft -= Seconds;
        if (ActiveSecondsLeft <= 0.f) { Exhaust(); }
    }
    else if (CooldownSeconds > 0.f)
    {
        CooldownSeconds -= Seconds;
        if (CooldownSeconds <= 0.f) { Reset(); }
    }
}

int FDefensiveField::Absorb(int Damage)
{
    const int Spent = std::min(Available(), Damage);
    Charge -= Spent;
    if (Spent > 0 && Charge == 0) { Exhaust(); }
    return Damage - Spent;
}
}
