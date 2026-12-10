#pragma once

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "SportMatch.h"
#include "CoreMinimal.h"

class FOrdnanceSequenceReview
{
public:
    void Configure();
    bool IsActive() const { return !Directory.IsEmpty(); }
    void Drive(Skirmball::FSportMatch& Match);
    void Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre);
private:
    FString Directory;
    bool bFired = false;
    int32 NextImage = 0;
    float CaptureOffsetMs = 0.f;
};
#endif
