#include "MatchRandom.h"
#include <limits>
#include <cstdlib>

namespace Skirmball
{
namespace
{
constexpr int32_t Modulus = std::numeric_limits<int32_t>::max();
int32_t Difference(int32_t A, int32_t B)
{
    const uint32_t Bits = static_cast<uint32_t>(A) - static_cast<uint32_t>(B);
    const int64_t D = Bits <= uint32_t(Modulus) ? int64_t(Bits) : int64_t(Bits) - (int64_t(1) << 32);
    return static_cast<int32_t>(D < 0 ? D + Modulus : D);
}
}

FMatchRandom::FMatchRandom(int32_t Seed)
{
    const int32_t Magnitude = Seed == std::numeric_limits<int32_t>::min() ? Modulus : std::abs(Seed);
    int32_t Previous = 161803398 - Magnitude;
    History[55] = Previous;
    int32_t Current = 1;
    for (int I = 1; I < 55; ++I)
    {
        const int Index = (21 * I) % 55;
        History[Index] = Current;
        Current = Difference(Previous, Current);
        Previous = History[Index];
    }
    for (int Pass = 0; Pass < 4; ++Pass)
    {
        for (int I = 1; I < 56; ++I) { History[I] = Difference(History[I], History[1 + (I + 30) % 55]); }
    }
}

double FMatchRandom::Fraction()
{
    if (++First == 56) { First = 1; }
    if (++Second == 56) { Second = 1; }
    int32_t Value = Difference(History[First], History[Second]);
    if (Value == Modulus) { --Value; }
    History[First] = Value;
    return Value * (1. / Modulus);
}

int FMatchRandom::Below(int ExclusiveMaximum)
{
    return static_cast<int>(Fraction() * ExclusiveMaximum);
}
}
