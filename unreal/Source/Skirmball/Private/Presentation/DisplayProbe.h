#pragma once
#include "CoreMinimal.h"

class FDisplayProbe
{
public:
    void Sample(uint32 Tick, int Robots, int Projectiles, int Width, int Height);
private:
    struct FFrame { double Milliseconds; uint32 Tick; int Robots; int Projectiles; uint32 Present, Refresh, Sync; int64 SyncQpc; };
    TArray<FFrame> Frames;
    FString Output;
    double First = 0;
    double Previous = 0;
    uint64 LastFrame = MAX_uint64;
    bool bCaptureImage = false;
    bool bCaptured = false;
    bool bInitialized = false;
    bool bDone = false;
};
