#pragma once

#include <array>
#include <cstdint>

namespace Skirmball
{
class FFrameTimeHistory
{
public:
    static constexpr int ColumnCount = 200;
    static constexpr double ColumnSeconds = .05;

    // Returns true when another half-second FPS sample is available.
    bool Record(double FrameSeconds);
    double ColumnMilliseconds(int OldestFirstIndex) const;
    double PeakMilliseconds() const;
    double AverageFps() const { return LastAverageFps; }

private:
    std::array<double, ColumnCount> Peaks {};
    std::int64_t CurrentColumn = 0;
    double ElapsedSeconds = 0.;
    double AverageSeconds = 0.;
    int AverageFrames = 0;
    double LastAverageFps = 0.;
};
}
