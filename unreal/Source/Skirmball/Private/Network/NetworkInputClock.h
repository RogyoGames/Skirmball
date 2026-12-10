#pragma once
#include <cmath>

namespace Skirmball
{
// Emit at most one freshly sampled command per client update. Keep one missed deadline through short
// render jitter. A suspension spanning three deadlines starts again at the current clock phase.
inline bool SpendNetworkInputPeriod(double& Accumulated, double Period)
{
    if (Accumulated < Period) { return false; }
    Accumulated = Accumulated < 3. * Period ? Accumulated - Period : std::fmod(Accumulated, Period);
    return true;
}
}
