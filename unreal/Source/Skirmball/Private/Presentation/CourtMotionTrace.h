#pragma once

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "CoreMinimal.h"
#include "Containers/ChunkedArray.h"

class FMatchCamera;
struct FMatchView;

// Positions use the court clock and the actual camera bounds, including the split-room layout.
class FCourtMotionTrace
{
public:
    void Sample(uint32 FrameIndex, const FMatchView& View, const FMatchCamera& Camera);
    void Reset();
    bool Save(const FString& Path);
private:
    struct FRange { uint32 Frame, Robots, Shots; };
    struct FPoint { uint32 Id; float X, Y; };
    TArray<FRange> Ranges;
    TChunkedArray<FPoint> Points;
    TArray<uint8> ShotOpacities;
    struct FHiddenShot { uint32 Frame, Id; };
    TArray<FHiddenShot> HiddenShots;
};
#endif
