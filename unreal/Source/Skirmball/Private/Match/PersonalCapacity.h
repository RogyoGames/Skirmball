#pragma once
#include "LockerRoom.h"

namespace Skirmball
{
struct FPersonalCapacity
{
    bool Healing = false;
    float BoostSeconds = 0;
    int Shield = 0;
    int Reflector = 0;
    float Deflection = 0;

    void Advance(float Seconds, bool OnCourt, int& Health);
    void Toggle(ECapacity Selected);
    void Recover();
    bool Absorb(int Damage);

private:
    float HealAge = 0;
    float ShieldLife = 0;
    float ReflectorLife = 0;
};
}
