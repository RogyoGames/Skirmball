#pragma once

#include <cmath>

namespace Skirmball::MatchMath
{
// Small rotations accumulate over thousands of driving steps. Both builds evaluate the same
// low-angle polynomials before rounding to float. At 1/128 rad the omitted cosine term is below 1.6e-10.
inline float Sin(float Radians)
{
    const double Angle = Radians;
    if (std::abs(Angle) < 1. / 128.) { return static_cast<float>(Angle - Angle * Angle * Angle / 6.); }
    return static_cast<float>(std::sin(Angle));
}

inline float Cos(float Radians)
{
    const double Angle = Radians;
    if (std::abs(Angle) < 1. / 128.) { return static_cast<float>(1. - Angle * Angle * .5); }
    return static_cast<float>(std::cos(Angle));
}

inline float Atan2(float Y, float X)
{
    // At this positive-axis slope atan differs from its tangent by less than 6.1e-13 radians.
    if (X > 0.f && std::abs(Y) < X * (1.f / 8192.f)) { return Y / X; }
    return static_cast<float>(std::atan2(static_cast<double>(Y), static_cast<double>(X)));
}

inline float Exp(float Exponent)
{
    return static_cast<float>(std::exp(static_cast<double>(Exponent)));
}
}
