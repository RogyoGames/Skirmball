#pragma once

#include <array>
#include <cstdint>

namespace Skirmball
{
// Seeded subtractive generator used by the approved rules. A referee owns its sequence.
class FMatchRandom
{
public:
    explicit FMatchRandom(int32_t Seed = 0);
    double Fraction();
    int Below(int ExclusiveMaximum);
private:
    std::array<int32_t, 56> History {};
    int First = 0, Second = 21;
};
}
