#pragma once

namespace Skirmball
{
class FDefensiveField
{
public:
    FDefensiveField(int Capacity, float DurationSeconds);
    int Available() const { return bActive ? Charge : 0; }
    float Reserve() const { return static_cast<float>(Charge) / Capacity; }
    void Toggle();
    void Step(float Seconds);
    int Absorb(int Damage);
    void Reset();

private:
    void Exhaust();
    int Capacity, Charge;
    float DurationSeconds, ActiveSecondsLeft;
    float CooldownSeconds = 0.f;
    bool bActive = false;
};
}
