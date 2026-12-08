#include "FrameTimeHistory.h"

#include <algorithm>
#include <cmath>

namespace Skirmball
{
bool FFrameTimeHistory::Record(double FrameSeconds)
{
    if (!std::isfinite(FrameSeconds) || FrameSeconds <= 0.) { return false; }

    ElapsedSeconds += FrameSeconds;
    const auto NextColumn = static_cast<std::int64_t>(std::floor(ElapsedSeconds / ColumnSeconds));
    if (NextColumn - CurrentColumn >= ColumnCount)
    {
        Peaks.fill(0.);
    }
    else
    {
        for (auto Column = CurrentColumn + 1; Column <= NextColumn; ++Column)
        {
            Peaks[Column % ColumnCount] = 0.;
        }
    }
    CurrentColumn = NextColumn;
    auto& CurrentPeak = Peaks[CurrentColumn % ColumnCount];
    CurrentPeak = std::max(CurrentPeak, FrameSeconds * 1000.);

    ++AverageFrames;
    AverageSeconds += FrameSeconds;
    if (AverageSeconds < .5) { return false; }
    LastAverageFps = AverageFrames / AverageSeconds;
    AverageFrames = 0;
    AverageSeconds = 0.;
    return true;
}

double FFrameTimeHistory::ColumnMilliseconds(int OldestFirstIndex) const
{
    return Peaks[(CurrentColumn + 1 + OldestFirstIndex) % ColumnCount];
}

double FFrameTimeHistory::PeakMilliseconds() const
{
    return *std::max_element(Peaks.begin(), Peaks.end());
}
}
