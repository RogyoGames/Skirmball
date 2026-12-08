#include "FrameTimeHistory.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

using Skirmball::FFrameTimeHistory;

static void Require(bool Condition, const char* What)
{
    if (!Condition) { std::fprintf(stderr, "%s\n", What); std::exit(1); }
}

int main()
{
    FFrameTimeHistory History;
    constexpr int Newest = FFrameTimeHistory::ColumnCount - 1;
    History.Record(0.);
    History.Record(-1.);
    History.Record(std::numeric_limits<double>::quiet_NaN());
    Require(History.PeakMilliseconds() == 0., "Empty history must be zero.");

    History.Record(.02);
    History.Record(.01);
    Require(History.ColumnMilliseconds(Newest) == 20., "A column keeps its slowest frame.");
    History.Record(.125);
    Require(History.ColumnMilliseconds(Newest - 3) == 20., "History scrolls oldest first.");
    Require(History.ColumnMilliseconds(Newest - 2) == 0. && History.ColumnMilliseconds(Newest - 1) == 0.,
            "A stall leaves gaps for buckets without frames.");
    Require(History.PeakMilliseconds() == 125., "The numeric peak keeps stalls beyond the graph scale.");
    for (int I = 0; I < 1400; ++I) { History.Record(.0078125); }
    Require(History.PeakMilliseconds() == 7.8125, "Samples expire after ten visible seconds.");
    History.Record(12.);
    Require(History.ColumnMilliseconds(Newest - 1) == 0. && History.ColumnMilliseconds(Newest) == 12000.,
            "A long stall clears the entire previous window.");

    FFrameTimeHistory Rates;
    for (int I = 0; I < 63; ++I) { Require(!Rates.Record(.0078125), "Early average refresh."); }
    Require(Rates.Record(.0078125) && Rates.AverageFps() == 128., "FPS uses frame count over elapsed time.");
    Require(Rates.Record(1.25) && std::abs(Rates.AverageFps() - .8) < .000001,
            "The average counts one frame for a stall.");
}
