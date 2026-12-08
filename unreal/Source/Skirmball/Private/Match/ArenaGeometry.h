#pragma once

#include <algorithm>
#include <cmath>

namespace Skirmball
{
struct FPoint
{
    float X = 0;
    float Y = 0;

    FPoint operator+(FPoint Other) const { return {X + Other.X, Y + Other.Y}; }
    FPoint operator-(FPoint Other) const { return {X - Other.X, Y - Other.Y}; }
    FPoint operator*(float Scale) const { return {X * Scale, Y * Scale}; }
    FPoint InterpolateTo(FPoint Target, float Fraction) const { return *this + (Target - *this) * Fraction; }
    float Dot(FPoint Other) const { return X * Other.X + Y * Other.Y; }
    float LengthSquared() const { return Dot(*this); }
    FPoint Limited(float Maximum = 1.f) const;
};

inline FPoint UnitDirection(FPoint Delta, FPoint Fallback = {})
{
    const float Squared = Delta.LengthSquared();
    return Squared > .00001f ? Delta * (1.f / std::sqrt(Squared)) : Fallback;
}

// Returns the first normalized instant of contact. Works for two moving discs.
bool FirstContact(FPoint Start, FPoint End, FPoint OtherStart, FPoint OtherEnd,
                  float CombinedRadius, float& Time);
}
