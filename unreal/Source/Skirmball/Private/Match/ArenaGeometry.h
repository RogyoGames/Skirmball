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
    FPoint operator/(float Divisor) const { return {X / Divisor, Y / Divisor}; }
    FPoint InterpolateTo(FPoint Target, float Fraction) const { return *this + (Target - *this) * Fraction; }
    FPoint Normalized() const { return *this * (1.f / std::sqrt(LengthSquared())); }
    float Dot(FPoint Other) const { return X * Other.X + Y * Other.Y; }
    float LengthSquared() const { return Dot(*this); }
    FPoint Limited(float Maximum = 1.f) const;
};

inline FPoint UnitDirection(FPoint Delta, FPoint Fallback = {})
{
    const float Squared = Delta.LengthSquared();
    if (Squared <= .00001f) { return Fallback; }
    const float Length = std::sqrt(Squared);
    return {Delta.X / Length, Delta.Y / Length};
}

// Returns the first normalized instant of contact. Works for two moving discs.
bool FirstContact(FPoint Start, FPoint End, FPoint OtherStart, FPoint OtherEnd,
                  float CombinedRadius, float& Time);
}
