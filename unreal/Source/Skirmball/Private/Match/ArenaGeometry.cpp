#include "ArenaGeometry.h"

namespace Skirmball
{
FPoint FPoint::Limited(float Maximum) const
{
    const float Squared = LengthSquared();
    return Squared > Maximum * Maximum ? *this * (Maximum / std::sqrt(Squared)) : *this;
}

bool FirstContact(FPoint Start, FPoint End, FPoint OtherStart, FPoint OtherEnd,
                  float CombinedRadius, float& Time)
{
    const FPoint Offset = Start - OtherStart;
    const FPoint Delta = (End - Start) - (OtherEnd - OtherStart);
    const float C = Offset.LengthSquared() - CombinedRadius * CombinedRadius;
    if (C <= 0.f) { Time = 0.f; return true; }
    const float A = Delta.LengthSquared();
    const float B = Offset.Dot(Delta);
    const float Discriminant = B * B - A * C;
    if (A < 1.e-12f || B >= 0.f || Discriminant < 0.f) { return false; }
    Time = C / (-B + std::sqrt(Discriminant));
    return Time >= 0.f && Time <= 1.f;
}
}
