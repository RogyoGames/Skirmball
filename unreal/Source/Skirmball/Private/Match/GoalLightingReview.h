#pragma once

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "SportMatch.h"
#include "CoreMinimal.h"

// Rehearse the approved player's wide-camera pass and shot using the live local rule step.
class FGoalLightingReview
{
public:
    bool Configure();
    bool IsActive() const { return !Directory.IsEmpty(); }
    void Drive(Skirmball::FSportMatch& Match,
               std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands);
    void Capture(const Skirmball::FSportMatch& Match, bool bResultVisible);

private:
    FString Directory;
    int32 Team = 0;
    int32 NeutralFrame = 0;
    int32 GoalFrame = 0;
    uint8 PreviousPass = 0;
    uint8 PreviousShot = 0;
};
#endif
