#pragma once

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "SportMatch.h"
#include "CoreMinimal.h"

class FRescueSequenceReview
{
public:
    bool Configure();
    bool IsActive() const { return !Directory.IsEmpty(); }
    void Drive(Skirmball::FSportMatch& Match,
               std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands);
    void Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre);

private:
    FString Directory;
    bool bKnockoutTriggered = false;
    int32 ContactIndex = 0, PickupIndex = 0, DeliveryIndex = 0;
};
#endif
