#include "RefereeTiming.h"

#if UE_SERVER && !UE_BUILD_SHIPPING
#include <algorithm>

void FRefereeTiming::Record(uint32 Before, uint32 After, double StartedAt)
{
    if (Previous == 0)
    {
        First = Previous = StartedAt;
        InitialTick = After;
        return;
    }
    const double Interval = (StartedAt-Previous)*1000.;
    Intervals[Count++] = Interval;
    Previous = StartedAt;
    RuleMaximum = FMath::Max(RuleMaximum,(FPlatformTime::Seconds()-StartedAt)*1000.);
    Catchups += After-Before > 1;
    OverTwenty += Interval > 20.;
    if (Count != Samples) { return; }
    std::sort(Intervals,Intervals+Samples);
    UE_LOG(LogTemp,Display,TEXT("Skirmball referee timing tick=%u rate=%.3f frame_p50_ms=%.3f frame_p99_ms=%.3f frame_max_ms=%.3f over20=%d catchups=%d rules_max_ms=%.3f"),
        After,(After-InitialTick)/(StartedAt-First),Intervals[Samples/2],Intervals[Samples*99/100],
        Intervals[Samples-1],OverTwenty,Catchups,RuleMaximum);
    First = StartedAt;
    InitialTick = After;
    Count = Catchups = OverTwenty = 0;
    RuleMaximum = 0;
}
#endif
