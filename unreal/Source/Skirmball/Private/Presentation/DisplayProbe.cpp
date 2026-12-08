#include "DisplayProbe.h"
#include "../Network/RemoteMatchHistory.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"
#if PLATFORM_WINDOWS && !UE_SERVER && !UE_BUILD_SHIPPING
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "DynamicRHI.h"
#include "RHIResources.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

void FDisplayProbe::RecordRemote(double Tick, double MotionTick, uint32 Latest, int Seat, FVector2D At, Skirmball::FPoint Facing, FVector2D Ball, int Carrier, int Flight, int Charge)
{
    if (!bDone && !Frames.IsEmpty() && LastFrame == GFrameCounter)
    {
        auto& Frame = Frames.Last();
        Frame.ViewTick = Tick;
        Frame.MotionTick = MotionTick;
        Frame.LatestTick = Latest;
        Frame.RemoteSeat = Seat;
        Frame.RemoteAt = At;
        Frame.Facing = Facing;
        Frame.BallAt = Ball;
        Frame.Carrier = Carrier;
        Frame.Flight = Flight;
        Frame.Charge = Charge;
    }
}

void FDisplayProbe::RecordRemoteRig(int Seat, bool bHolding)
{
    if (!bDone && !Frames.IsEmpty() && LastFrame == GFrameCounter)
    {
        Frames.Last().VisibleRigs |= 1 << Seat;
        if (bHolding) { Frames.Last().CarryingRigs |= 1 << Seat; }
    }
}

void FDisplayProbe::RecordObjects(const FMatchView& View)
{
    if (bDone || Frames.IsEmpty() || LastFrame != GFrameCounter) { return; }
    auto& Frame = Frames.Last();
    if (!View.From.RobotViews.IsEmpty())
    {
        Frame.RobotId = View.From.RobotViews[0].Id;
        Frame.RobotAt = View.RobotPosition(0);
    }
    if (!View.From.ShotViews.IsEmpty())
    {
        Frame.ShotId = View.From.ShotViews[0].Id;
        Frame.ShotAt = View.ShotPosition(0);
    }
}

void FDisplayProbe::RecordPose(float RequestedSeconds, float UploadedSeconds, int UploadStatus, float CompletedSeconds)
{
    if (!bDone && !Frames.IsEmpty() && LastFrame == GFrameCounter)
    {
        Frames.Last().RequestedPose = RequestedSeconds;
        Frames.Last().UploadedPose = UploadedSeconds;
        Frames.Last().CompletedPose = CompletedSeconds;
        Frames.Last().PoseUploadStatus = UploadStatus;
    }
}

void FDisplayProbe::Sample(double FrameStartedAt, uint32 Tick, int Robots, int Projectiles, int Width, int Height, bool bCourtReady, bool bFullTime)
{
#if !(UE_BUILD_SHIPPING || UE_SERVER)
    if (!bInitialized)
    {
        bInitialized = true;
        bStopAtFullTime = FParse::Param(FCommandLine::Get(), TEXT("SkirmballMeasureRound"));
        bCaptureImage = FParse::Param(FCommandLine::Get(), TEXT("SkirmballCaptureImage"));
        FParse::Value(FCommandLine::Get(), TEXT("SkirmballDisplayProbe="), Output);
        if (!Output.IsEmpty())
        {
            FParse::Value(FCommandLine::Get(), TEXT("SkirmballDisplayWarmup="), WarmupSeconds);
            FParse::Value(FCommandLine::Get(), TEXT("SkirmballDisplaySeconds="), SampleSeconds);
            WarmupSeconds = FMath::Clamp(WarmupSeconds, 0., 300.);
            SampleSeconds = FMath::Clamp(SampleSeconds, 10., 300.);
            bSampleSwapChain = !FParse::Param(FCommandLine::Get(), TEXT("SkirmballEngineFramesOnly"));
            Frames.Reserve(FMath::CeilToInt(SampleSeconds * 125.));
        }
    }
    if (Output.IsEmpty() || bDone || GFrameCounter == LastFrame) { return; }
    LastFrame = GFrameCounter;
    const double Now = FrameStartedAt;
    if (WindowOrigin == 0) { WindowOrigin = Now; }
    if (bCaptureImage && !bCaptured && bCourtReady && Now - WindowOrigin >= FMath::Max(0., WarmupSeconds - 3.))
    {
        bCaptured = true;
        FScreenshotRequest::RequestScreenshot(Output + TEXT(".png"), false, false);
    }
    if (Now - WindowOrigin < WarmupSeconds) { return; }
    if (First == 0)
    {
        First = Previous = Now;
        UE_LOG(LogTemp, Display, TEXT("Skirmball display trace started"));
        return;
    }
    FFrame Sample {(Now - Previous)*1000.0, Tick, Robots, Projectiles, 0, 0, 0, 0,
        bCourtReady, (FPlatformTime::Seconds()-FrameStartedAt)*1000., -1, 0};
#if PLATFORM_WINDOWS
    // Windows Graphics Capture reports the same performance counter in 100 ns units.
    Sample.HudTime100ns = FMath::RoundToInt64(double(FPlatformTime::Cycles64()) * FPlatformTime::GetSecondsPerCycle64() * 1.e7);
    if (bSampleSwapChain && GEngine && GEngine->GameViewport && FSlateApplication::IsInitialized() && GDynamicRHI &&
        (GDynamicRHI->GetInterfaceType() == ERHIInterfaceType::D3D12 || GDynamicRHI->GetInterfaceType() == ERHIInterfaceType::D3D11))
    {
        const auto Window = GEngine->GameViewport->GetWindow();
        const auto Renderer = FSlateApplication::Get().GetRenderer();
        auto* View = Window && Renderer ? static_cast<FRHIViewport*>(Renderer->GetViewportResource(*Window)) : nullptr;
        auto* Chain = View ? static_cast<IDXGISwapChain*>(View->GetNativeSwapChain()) : nullptr;
        DXGI_FRAME_STATISTICS Stats {};
        if (Chain)
        {
            Sample.FrameStatsResult = static_cast<int32>(Chain->GetFrameStatistics(&Stats));
            UINT Submitted = 0;
            if (SUCCEEDED(Chain->GetLastPresentCount(&Submitted))) { Sample.Submitted = Submitted; }
        }
        if (Chain && SUCCEEDED(Sample.FrameStatsResult))
        {
            Sample.Present = Stats.PresentCount; Sample.Refresh = Stats.PresentRefreshCount;
            Sample.Sync = Stats.SyncRefreshCount; Sample.SyncQpc = Stats.SyncQPCTime.QuadPart;
        }
    }
#endif
    Frames.Add(Sample);
    Previous = Now;
    if (Now - First < SampleSeconds && !(bStopAtFullTime && bFullTime)) { return; }
    bDone = true;
    FString Csv = TEXT("game_frame_ms,referee_tick,robots,projectiles,present_id,present_refresh,sync_refresh,sync_qpc,court_ready,rig_prepare_ms,dxgi_statistics_result,submitted_presents,requested_pose_s,uploaded_pose_s,pose_upload_status,view_tick,latest_tick,remote_seat,remote_x,remote_y,facing_x,facing_y,ball_x,ball_y,carrier,flight,charge,hud_time_100ns,motion_tick,completed_pose_s,visible_remote_mask,carrying_remote_mask,robot_id,robot_x,robot_y,shot_id,shot_x,shot_y\n");
    for (const FFrame& Frame : Frames)
    {
        Csv += FString::Printf(TEXT("%.4f,%u,%d,%d,%u,%u,%u,%lld,%d,%.4f,%d,%u,%.6f,%.6f,%d,%.5f,%u,%d,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%d,%d,%d,%lld,%.5f,%.6f,%d,%d,%u,%.5f,%.5f,%u,%.5f,%.5f\n"), Frame.Milliseconds, Frame.Tick, Frame.Robots, Frame.Projectiles, Frame.Present, Frame.Refresh, Frame.Sync, Frame.SyncQpc, int(Frame.bCourtReady), Frame.RigPrepareMs, Frame.FrameStatsResult, Frame.Submitted, Frame.RequestedPose, Frame.UploadedPose, Frame.PoseUploadStatus, Frame.ViewTick, Frame.LatestTick, Frame.RemoteSeat, Frame.RemoteAt.X, Frame.RemoteAt.Y, Frame.Facing.X, Frame.Facing.Y, Frame.BallAt.X, Frame.BallAt.Y, Frame.Carrier, Frame.Flight, Frame.Charge, Frame.HudTime100ns, Frame.MotionTick, Frame.CompletedPose, Frame.VisibleRigs, Frame.CarryingRigs, Frame.RobotId, Frame.RobotAt.X, Frame.RobotAt.Y, Frame.ShotId, Frame.ShotAt.X, Frame.ShotAt.Y);
    }
    const bool bSaved = FFileHelper::SaveStringToFile(Csv, *(Output + TEXT(".csv")));
    UE_LOG(LogTemp, Display, TEXT("Skirmball display probe %dx%d frames=%d saved=%d"), Width, Height, Frames.Num(), bSaved);
    FPlatformMisc::RequestExit(false);
#endif
}
