#pragma once

#include "MatchFrame.h"

// Maximum drawn offset after six missing ticks. The referee remains the only source of robot actions.
namespace Skirmball::RemoteRobotMotion
{
    constexpr double HorizonTicks = 6.;
    FVector2D Observe(const FMatchFrame& Earlier, int PreviousIndex, const FMatchFrame& Latest, int Index);
}
