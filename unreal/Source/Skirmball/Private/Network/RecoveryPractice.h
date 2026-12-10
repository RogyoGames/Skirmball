#pragma once

#if !UE_BUILD_SHIPPING
#include "PracticeCourtView.h"

namespace Skirmball
{
class FRecoveryPractice
{
public:
    FSeatCommand Choose(const FPracticeCourtView& View, int Seat);
private:
    uint32_t NextDashTick = 0;
    int ServingSeat = 0;
};
}
#endif
