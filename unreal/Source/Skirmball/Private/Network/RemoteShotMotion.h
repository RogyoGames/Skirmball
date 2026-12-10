#pragma once

#include "MatchFrame.h"

namespace Skirmball::RemoteShotMotion
{
    constexpr double HorizonTicks = 6.;
    struct FTravel
    {
        FVector2D MetresPerTick = FVector2D::ZeroVector;
        double SafeTicks = 0.;
        double FadeContactTicks = TNumericLimits<double>::Max();
        FVector2D Offset(double Ticks) const { return MetresPerTick * FMath::Clamp(Ticks, 0., SafeTicks); }
    };
    bool SameTrajectory(const FShotAppearance& A, const FShotAppearance& B);
    float RemainingOpacity(uint8 ReceivedFade, double ElapsedTicks);
    FTravel Observe(const FMatchFrame& Earlier, int PreviousIndex, const FMatchFrame& Latest, int Index);
}
