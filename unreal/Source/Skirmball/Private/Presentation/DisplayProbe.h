#pragma once
#include "CoreMinimal.h"

class FDisplayProbe
{
public:
    void Sample(double FrameStartedAt, uint32 Tick, int Robots, int Projectiles, int Width, int Height, bool bCourtReady);
private:
    struct FFrame { double Milliseconds; uint32 Tick; int Robots; int Projectiles; uint32 Present, Refresh, Sync; int64 SyncQpc;
        bool bCourtReady; double RigPrepareMs; int32 FrameStatsResult; uint32 Submitted; };
    TArray<FFrame> Frames;
    FString Output;
    double First = 0;
    double WindowOrigin = 0;
    double WarmupSeconds = 0;
    double SampleSeconds = 35;
    bool bSampleSwapChain = true;
    double Previous = 0;
    uint64 LastFrame = MAX_uint64;
    bool bCaptureImage = false;
    bool bCaptured = false;
    bool bInitialized = false;
    bool bDone = false;
};
