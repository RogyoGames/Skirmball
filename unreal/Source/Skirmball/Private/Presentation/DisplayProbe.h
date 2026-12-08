#pragma once
#include "CoreMinimal.h"

#include "../Match/ArenaGeometry.h"

class FDisplayProbe
{
public:
    bool IsTracing() const { return !Output.IsEmpty() && !bDone; }
    void RecordRemote(double Tick, double MotionTick, uint32 Latest, int Seat, FVector2D At, Skirmball::FPoint Facing, FVector2D Ball, int Carrier, int Flight, int Charge);
    void RecordPose(float RequestedSeconds, float UploadedSeconds, int UploadStatus, float CompletedSeconds);
    void RecordRemoteRig(int Seat, bool bHolding);
    void RecordObjects(const struct FMatchView& View);
    void Sample(double FrameStartedAt, uint32 Tick, int Robots, int Projectiles, int Width, int Height, bool bCourtReady, bool bFullTime);
private:
    struct FFrame { double Milliseconds; uint32 Tick; int Robots; int Projectiles; uint32 Present, Refresh, Sync; int64 SyncQpc;
        bool bCourtReady; double RigPrepareMs; int32 FrameStatsResult; uint32 Submitted; float RequestedPose = -1.f, UploadedPose = -1.f; int PoseUploadStatus = -1;
        int64 HudTime100ns = 0; double MotionTick = -1; double ViewTick = -1; uint32 LatestTick = 0; int RemoteSeat = -1;
        float CompletedPose = -1.f;
        int VisibleRigs = 0, CarryingRigs = 0;
        uint32 RobotId = 0, ShotId = 0;
        FVector2D RobotAt = FVector2D::ZeroVector, ShotAt = FVector2D::ZeroVector;
        FVector2D RemoteAt = FVector2D::ZeroVector, BallAt = FVector2D::ZeroVector;
        Skirmball::FPoint Facing; int Carrier = -1, Flight = 0, Charge = 0; };
    TArray<FFrame> Frames;
    FString Output;
    double First = 0;
    double WindowOrigin = 0;
    double WarmupSeconds = 0;
    double SampleSeconds = 35;
    bool bSampleSwapChain = true;
    double Previous = 0;
    uint64 LastFrame = MAX_uint64;
    bool bStopAtFullTime = false;
    bool bCaptureImage = false;
    bool bCaptured = false;
    bool bInitialized = false;
    bool bDone = false;
};
