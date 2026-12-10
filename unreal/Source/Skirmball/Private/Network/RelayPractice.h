#pragma once

#if !UE_BUILD_SHIPPING
#include "PracticeCourtView.h"

namespace Skirmball
{
class FRelayPractice
{
public:
    FSeatCommand Choose(const FPracticeCourtView& View, int Seat);
private:
    uint32_t LastGoal = 0;
    int AttackingTeam = 0, LastCarrier = -1;
    int HoldTicks = 0, ReleaseCooldown = 0;
    int SelectorCooldown = 0;
    FPoint ThrowDirection;
    uint8_t Charge = 0, PreviousButtons = 0;
    bool bSawDefenderDown = false;
};
}
#endif
