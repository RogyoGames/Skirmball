#pragma once

#include "CoreMinimal.h"

// Track the discrete actions already submitted to the raster worker, on its own display clock.
class FChallengerPosePhases
{
public:
    void Reset() { Changes.Reset(); }

    void Record(const float (&Channels)[32])
    {
        const FPhase Phase = Read(Channels);
        if (Changes.IsEmpty() || Changes.Last().Phase != Phase) { Changes.Add({Channels[0], Phase}); }
    }

    bool NeedsCorrection(const float (&Displayed)[32])
    {
        const float Time = Displayed[0];
        int32 LastDue = 0;
        while (LastDue + 1 < Changes.Num() && Changes[LastDue + 1].Time <= Time) { ++LastDue; }
        if (LastDue) { Changes.RemoveAt(0, LastDue, EAllowShrinking::No); }
        return !Changes.IsEmpty() && Changes[0].Time <= Time && Changes[0].Phase != Read(Displayed);
    }

private:
    struct FPhase
    {
        bool HasBall, Down, Transported;
        bool operator==(const FPhase&) const = default;
    };
    static FPhase Read(const float (&Channels)[32]) { return {Channels[15] != 0.f, Channels[26] > 0.f, Channels[13] < 0.f}; }
    struct FChange { float Time; FPhase Phase; };
    TArray<FChange, TInlineAllocator<8>> Changes;
};
