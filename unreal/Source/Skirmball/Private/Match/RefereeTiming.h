#pragma once
#include "CoreMinimal.h"

#if UE_SERVER && !UE_BUILD_SHIPPING
class FRefereeTiming
{
public:
    void Record(uint32 Before, uint32 After, double StartedAt);
private:
    static constexpr int Samples = 300;
    double Intervals[Samples] {};
    double RuleMaximum = 0;
    double Previous = 0;
    double First = 0;
    int Count = 0;
    uint32 InitialTick = 0;
    int Catchups = 0;
    int OverTwenty = 0;
};
#endif
