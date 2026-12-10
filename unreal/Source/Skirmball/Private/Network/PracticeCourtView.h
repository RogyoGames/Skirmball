#pragma once

#if !UE_BUILD_SHIPPING
#include "../Match/SportMatch.h"

namespace Skirmball
{
// Only fields visible to an ordinary connected client. The exercise issues standard controller samples.
struct FPracticeCourtView
{
    std::array<FPoint, 8> Positions {}, Velocities {};
    std::array<bool, 8> Active {};
    FPoint Ball, BallVelocity;
    uint32_t Tick = 0, GoalTick = 0;
    int Carrier = -1, Receiver = -1, RestartTeam = -1;
};
}
#endif
