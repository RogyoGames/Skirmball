#pragma once

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "SportMatch.h"
#include "CoreMinimal.h"

class FGuardSequenceReview
{
public:
    void Configure();
    bool IsActive() const { return !Directory.IsEmpty(); }
    void Drive(const Skirmball::FSportMatch& Match,
              std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands);
    void Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre);

private:
    FString Directory;
    int32 NextImage = 0;
    bool bHeld = false;
};
#endif
