#pragma once
#include "CoreMinimal.h"
#include "Containers/ChunkedArray.h"
#include "CourtMotionTrace.h"
#include "ReceptionDrawingTrace.h"
#include "ViewportClockTrace.h"

#include "../Match/ArenaGeometry.h"

class FDisplayProbe
{
public:
    bool IsTracing() const { return !Output.IsEmpty() && !bDone; }
    void RecordRemote(double Tick, double MotionTick, double GaitHorizon, uint32 Latest, int Seat, FVector2D At, Skirmball::FPoint Facing, FVector2D Ball, int Carrier, int Flight, int Charge);
    void RecordPose(float RequestedSeconds, float UploadedSeconds, int UploadStatus, float CompletedSeconds);
    void RecordRemoteRig(int Seat, bool bHolding, bool bSettled, bool bRefilling, uint8 Effects, FVector2D Ground, float UploadedSeconds,
                         float CompletedSeconds, float RequestedSeconds, int UploadStatus);
    void RecordOwner(int Seat, FVector2D At, float VisibleDashTravel);
    void RecordDrawingCost(double StartedAt, double RosterAt, float HistogramPeakMs);
    void RecordObjects(const struct FMatchView& View, const class FMatchCamera& Camera);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    FReceptionDrawingTrace* Receiving() { return IsTracing() && Reception.IsEnabled() ? &Reception : nullptr; }
    bool WantsDeliveryImages() const { return bCaptureRemoteScans && DeliveryExposure < 3 && IsTracing(); }
    void CaptureDelivery(int Seat, uint16 Knockout, double ViewTick, float Progress, FVector2D At, float Scale, FIntPoint Viewport);
    void RecordPatient(int Seat, uint16 Knockout, double ViewTick, float DownAge, bool bRemote, bool bDrawn,
        bool bCarried, bool bSettled, const struct FPatientScan& Scan, const class FChallengerDrawing& Drawing);
#endif
    void Sample(double FrameStartedAt, uint32 Tick, int Robots, int Projectiles, int Width, int Height, bool bCourtReady, bool bFullTime);
private:
    struct FFrame { double Milliseconds; uint32 Tick; int Robots; int Projectiles; uint32 Present, Refresh, Sync; int64 SyncQpc;
        bool bCourtReady; double RigPrepareMs; int32 FrameStatsResult; uint32 Submitted; float RequestedPose = -1.f, UploadedPose = -1.f; int PoseUploadStatus = -1;
        int Foreground = -1;
        float HudMs = -1.f, RosterMs = -1.f, LatestGpuMs = -1.f, HistogramPeakMs = -1.f;
        double GaitHorizon = 6.;
        float GameMs = 0.f, GameWaitMs = 0.f, RenderMs = 0.f, RenderWaitMs = 0.f, RhiMs = 0.f, SwapMs = 0.f;
        int DrawCalls = 0;
        int OwnerSeat = -1;
        FVector2D OwnerAt = FVector2D::ZeroVector;
        float OwnerDashTravel = 0.f;
        int64 HudTime100ns = 0; double MotionTick = -1; double ViewTick = -1; uint32 LatestTick = 0; int RemoteSeat = -1;
        float CompletedPose = -1.f;
        int VisibleRigs = 0, CarryingRigs = 0;
        uint32 RobotId = 0, ShotId = 0;
        FVector2D RobotAt = FVector2D::ZeroVector, ShotAt = FVector2D::ZeroVector;
        FVector2D RemoteAt = FVector2D::ZeroVector, BallAt = FVector2D::ZeroVector;
        Skirmball::FPoint Facing; int Carrier = -1, Flight = 0, Charge = 0; };
    struct FPoseSample
    {
        double MotionTick = 0.;
        uint32 LatestTick = 0;
        FVector2D Ground = FVector2D::ZeroVector;
        float Uploaded = -1.f, Completed = -1.f, Requested = -1.f;
        int UploadStatus = 0;
        uint8 Effects = 0;
    };
    struct FRigTrace
    {
        uint64 LastFrame = MAX_uint64;
        int VisibleFrames = 0, MovingFrames = 0, RepeatedMovingFrames = 0;
        bool bHandDisagreed = false;
        double HeldMs = 0., LongestHoldMs = 0., VisibleMs = 0., MovingMs = 0.;
        int SettledMovingFrames = 0;
        int RefillMovingFrames = 0, RefillNewDrawings = 0;
        double RefillHeldMs = 0., LongestRefillHoldMs = 0., RefillMovingMs = 0.;
        double ActiveHeldMs = 0., LongestActiveHoldMs = 0.;
        uint32 ActiveHoldTick = 0;
        FPoseSample LastSample, HoldStart, LongestStart, LongestEnd;
    };
    struct FHandTransition
    {
        double Tick, MotionTick;
        uint32 LatestTick;
        int Seat, Carrier, UploadStatus;
        bool Holding;
        float Uploaded, Completed, Requested;
    };
    TArray<FHandTransition, TInlineAllocator<16>> HandTransitions;
    FRigTrace Rigs[8];
#if PLATFORM_WINDOWS && !UE_SERVER && !UE_BUILD_SHIPPING
    FViewportClockTrace ViewportClocks;
    bool bTrackViewportClocks = false;
#endif
#if !UE_BUILD_SHIPPING && !UE_SERVER
    FCourtMotionTrace CourtMotion;
    FReceptionDrawingTrace Reception;
    struct FPatientStage { int32 Knockout = -1, Phase = -1, Bin = -1; bool bSettled = false; };
    FPatientStage PatientStages[8];
    FString PatientSamples;
    bool bCaptureRemoteScans = false;
    int32 DeliverySeat = INDEX_NONE, DeliveryExposure = 0;
    uint16 DeliveryKnockout = 0;
    double DeliveryLastSeen = 0.;
    bool bTrackWholeCourt = false;
#endif
    void WriteRigSummary() const;
    // Recording an uncapped viewport must not copy earlier frames when the measured FPS rises.
    TChunkedArray<FFrame> Frames;
    FFrame& LatestFrame() { return Frames[Frames.Num() - 1]; }
    FString Output;
    double First = 0;
    double WindowOrigin = 0;
    double WarmupSeconds = 0;
    double SampleSeconds = 35;
    bool bSampleSwapChain = true;
    bool bRequestCpuTrace = false, bOwnsCpuTrace = false;
    float HitchThresholdMs = 0.f;
    double StopTraceAt = 0.;
    double Previous = 0;
    uint64 LastFrame = MAX_uint64;
    bool bStopAtFullTime = false;
    bool bCaptureImage = false;
    bool bCaptured = false;
    bool bInitialized = false;
    bool bDone = false;
};
