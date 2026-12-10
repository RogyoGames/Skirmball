#pragma once

#include <cstdint>

namespace Skirmball
{
struct FChallengerMatchStats
{
    uint32_t Goals = 0;
    uint32_t Assists = 0;
    uint32_t Saves = 0;
    uint32_t Steals = 0;
    uint32_t OpponentsKnockedOut = 0;
    uint32_t TimesKnockedOut = 0;
};
}
