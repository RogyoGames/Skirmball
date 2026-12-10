#include "DisplayProbe.h"
#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "ChallengerDrawing.h"
#include "RescueDrawing.h"
#include "Misc/Crc.h"
#endif
#include "../Network/RemoteMatchHistory.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"
#if PLATFORM_WINDOWS && !UE_SERVER && !UE_BUILD_SHIPPING
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "GenericPlatform/GenericWindow.h"
#include "DynamicRHI.h"
#include "RHIResources.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

#if PLATFORM_WINDOWS && !UE_SERVER && !UE_BUILD_SHIPPING
#include "GPUProfiler.h"
#include "RenderTimer.h"
#include "RHIStats.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "ProfilingDebugging/TraceAuxiliary.h"
#endif

void FDisplayProbe::RecordDrawingCost(double StartedAt, double RosterAt, float HistogramPeakMs)
{
    if (!IsTracing() || Frames.IsEmpty() || LastFrame != GFrameCounter) { return; }
    const double Finished = FPlatformTime::Seconds();
    LatestFrame().HudMs = float((Finished - StartedAt) * 1000.);
    LatestFrame().RosterMs = float((Finished - RosterAt) * 1000.);
    LatestFrame().HistogramPeakMs = HistogramPeakMs;
}

void FDisplayProbe::RecordRemote(double Tick, double MotionTick, double GaitHorizon, uint32 Latest, int Seat, FVector2D At, Skirmball::FPoint Facing, FVector2D Ball, int Carrier, int Flight, int Charge)
{
    if (!bDone && !Frames.IsEmpty() && LastFrame == GFrameCounter)
    {
        auto& Frame = LatestFrame();
        Frame.ViewTick = Tick;
        Frame.MotionTick = MotionTick;
        Frame.GaitHorizon = GaitHorizon;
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

void FDisplayProbe::RecordRemoteRig(int Seat, bool bHolding, bool bSettled, bool bRefilling, uint8 Effects, FVector2D Ground, float UploadedSeconds,
                                   float CompletedSeconds, float RequestedSeconds, int UploadStatus)
{
    if (bDone || Frames.IsEmpty() || LastFrame != GFrameCounter || Seat < 0 || Seat >= UE_ARRAY_COUNT(Rigs)) { return; }
    auto& Frame = LatestFrame();
    Frame.VisibleRigs |= 1 << Seat;
    if (bHolding) { Frame.CarryingRigs |= 1 << Seat; }
    auto& Rig = Rigs[Seat];
    if (UploadedSeconds < 0.f || Rig.LastFrame == GFrameCounter) { return; }
    const bool bDisagrees = Frame.ViewTick >= 0. && (Frame.Carrier == Seat) != bHolding;
    if (bDisagrees && (!Rig.bHandDisagreed || Rig.LastFrame + 1 != GFrameCounter))
    {
        HandTransitions.Add({Frame.ViewTick, Frame.MotionTick, Frame.LatestTick, Seat, Frame.Carrier, UploadStatus,
                             bHolding, UploadedSeconds, CompletedSeconds, RequestedSeconds});
    }
    Rig.bHandDisagreed = bDisagrees;
    ++Rig.VisibleFrames;
    Rig.VisibleMs += Frame.Milliseconds;
    const bool Moving = Rig.VisibleFrames > 1 && Rig.LastFrame + 1 == GFrameCounter &&
        FVector2D::DistSquared(Ground, Rig.LastSample.Ground) > .000001;
    if (Moving) { ++Rig.MovingFrames; Rig.MovingMs += Frame.Milliseconds; }
    if (Moving && bSettled) { ++Rig.SettledMovingFrames; }
    const bool Repeated = Moving && UploadedSeconds == Rig.LastSample.Uploaded;
    if (bRefilling && Moving && !bSettled)
    {
        ++Rig.RefillMovingFrames;
        Rig.RefillMovingMs += Frame.Milliseconds;
        if (!Repeated) { ++Rig.RefillNewDrawings; }
        Rig.RefillHeldMs = Repeated ? Rig.RefillHeldMs + Frame.Milliseconds : 0.;
        Rig.LongestRefillHoldMs = FMath::Max(Rig.LongestRefillHoldMs, Rig.RefillHeldMs);
    }
    else { Rig.RefillHeldMs = 0.; }
    const FPoseSample Sample{Frame.MotionTick, Frame.LatestTick, Ground, UploadedSeconds, CompletedSeconds, RequestedSeconds, UploadStatus, Effects};
    if (Repeated && !bSettled && Rig.ActiveHeldMs == 0.) { Rig.HoldStart = Rig.LastSample; }
    Rig.ActiveHeldMs = Repeated && !bSettled ? Rig.ActiveHeldMs + Frame.Milliseconds : 0.;
    if (Rig.ActiveHeldMs > Rig.LongestActiveHoldMs)
    {
        Rig.LongestActiveHoldMs = Rig.ActiveHeldMs;
        Rig.ActiveHoldTick = Frame.Tick;
        Rig.LongestStart = Rig.HoldStart;
        Rig.LongestEnd = Sample;
    }
    if (Repeated)
    {
        ++Rig.RepeatedMovingFrames;
        Rig.HeldMs += Frame.Milliseconds;
        Rig.LongestHoldMs = FMath::Max(Rig.LongestHoldMs, Rig.HeldMs);
    }
    else { Rig.HeldMs = 0.; }
    Rig.LastSample = Sample;
    Rig.LastFrame = GFrameCounter;
}

void FDisplayProbe::WriteRigSummary() const
{
    for (const auto& Change : HandTransitions)
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball hand discrepancy seat=%d carrier=%d holding=%d tick=%.5f motion=%.5f latest=%u uploaded=%.6f completed=%.6f requested=%.6f upload_status=%d"),
               Change.Seat, Change.Carrier, int(Change.Holding), Change.Tick, Change.MotionTick, Change.LatestTick,
               Change.Uploaded, Change.Completed, Change.Requested, Change.UploadStatus);
    }
    FString Csv = TEXT("seat,visible_frames,moving_frames,repeated_moving_frames,visible_ms,moving_ms,longest_moving_hold_ms,settled_moving_frames,longest_active_hold_ms,active_hold_tick,refill_moving_frames,refill_new_drawings,refill_moving_ms,longest_refill_hold_ms\n");
    bool AnyVisible = false;
    for (int Seat = 0; Seat < UE_ARRAY_COUNT(Rigs); ++Seat)
    {
        const auto& Rig = Rigs[Seat];
        if (!Rig.VisibleFrames) { continue; }
        AnyVisible = true;
        if (Rig.LongestActiveHoldMs > 0.)
        {
            for (const auto* Sample : {&Rig.LongestStart, &Rig.LongestEnd})
            {
                UE_LOG(LogTemp, Display, TEXT("Skirmball longest active pose seat=%d endpoint=%s duration_ms=%.4f motion=%.5f latest=%u x=%.5f y=%.5f uploaded=%.6f completed=%.6f requested=%.6f status=%d effects=%u"),
                    Seat, Sample == &Rig.LongestStart ? TEXT("start") : TEXT("end"), Rig.LongestActiveHoldMs, Sample->MotionTick,
                    Sample->LatestTick, Sample->Ground.X, Sample->Ground.Y, Sample->Uploaded, Sample->Completed, Sample->Requested,
                    Sample->UploadStatus, uint32(Sample->Effects));
            }
        }
        Csv += FString::Printf(TEXT("%d,%d,%d,%d,%.3f,%.3f,%.4f,%d,%.4f,%u,%d,%d,%.3f,%.4f\n"), Seat, Rig.VisibleFrames, Rig.MovingFrames,
            Rig.RepeatedMovingFrames, Rig.VisibleMs, Rig.MovingMs, Rig.LongestHoldMs,
            Rig.SettledMovingFrames, Rig.LongestActiveHoldMs, Rig.ActiveHoldTick,
            Rig.RefillMovingFrames, Rig.RefillNewDrawings, Rig.RefillMovingMs, Rig.LongestRefillHoldMs);
    }
    if (AnyVisible && !FFileHelper::SaveStringToFile(Csv, *(Output + TEXT("-rigs.csv"))))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot save the remote rig evidence for %s"), *Output);
    }
}

void FDisplayProbe::RecordOwner(int Seat, FVector2D At, float VisibleDashTravel)
{
    if (!bDone && !Frames.IsEmpty() && LastFrame == GFrameCounter)
    {
        auto& Frame = LatestFrame();
        Frame.OwnerSeat = Seat;
        Frame.OwnerAt = At;
        Frame.OwnerDashTravel = VisibleDashTravel;
    }
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
void FDisplayProbe::CaptureDelivery(int Seat, uint16 Knockout, double ViewTick, float Progress, FVector2D At, float Scale, FIntPoint Viewport)
{
    if (!WantsDeliveryImages() || Frames.IsEmpty() || LastFrame != GFrameCounter) { return; }
    const double Margin = Scale * 2.;
    if (At.X < Margin || At.Y < Margin || At.X + Margin >= Viewport.X || At.Y + Margin >= .85 * Viewport.Y) { return; }
    constexpr float Ages[] = {.08f, .42f, .78f};
    if (Seat != DeliverySeat || Knockout != DeliveryKnockout)
    {
        if ((DeliverySeat != INDEX_NONE && ViewTick - DeliveryLastSeen < 60.) || Progress >= Ages[0] + .15f) { return; }
        DeliverySeat = Seat;
        DeliveryKnockout = Knockout;
        DeliveryExposure = 0;
    }
    DeliveryLastSeen = ViewTick;
    const float Target = Ages[DeliveryExposure];
    if (Progress < Target || Progress >= Target + .15f || FScreenshotRequest::IsScreenshotRequested()) { return; }
    const FString Name = FString::Printf(TEXT("delivery-%d-%u-%d"), Seat, uint32(Knockout), DeliveryExposure++);
    UE_LOG(LogTemp, Display, TEXT("Skirmball observed scan %s tick=%.3f progress=%.5f x=%.3f y=%.3f ppm=%.3f"),
        *Name, ViewTick, Progress, At.X, At.Y, Scale);
    FScreenshotRequest::RequestScreenshot(Output + TEXT("-") + Name + TEXT(".png"), false, false);
}

void FDisplayProbe::RecordPatient(int Seat, uint16 Knockout, double ViewTick, float DownAge, bool bRemote, bool bDrawn,
    bool bCarried, bool bSettled, const FPatientScan& Scan, const FChallengerDrawing& Drawing)
{
    if (!bTrackWholeCourt || bDone || Frames.IsEmpty() || LastFrame != GFrameCounter) { return; }
    enum { Contact, Pickup, Transport, Delivery };
    const int32 Phase = Scan.Active() ? (Scan.bDelivery ? Delivery : Pickup) : bCarried ? Transport : Contact;
    const int32 Bin = Scan.Active() ? FMath::FloorToInt(Scan.Progress * 6.f) : FMath::Clamp(FMath::FloorToInt(DownAge * 20.f), 0, 7);
    auto& Prior = PatientStages[Seat];
    if (Prior.Knockout == Knockout && Prior.Phase == Phase && Prior.Bin == Bin && Prior.bSettled == bSettled) { return; }
    Prior = {int32(Knockout), Phase, Bin, bSettled};
    float Painted = -1.f;
    const auto* Pixels = Drawing.UploadedPixels(Seat, Painted);
    const uint32 Crc = Pixels ? FCrc::MemCrc32(Pixels->GetData(), Pixels->Num()) : 0u;
    const TCHAR* Phases[] = {TEXT("contact"), TEXT("pickup"), TEXT("transport"), TEXT("delivery")};
    PatientSamples.Appendf(TEXT("%d,%u,%.6f,%s,%d,%.5f,%d,%d,%d,%d,%.6f,%08x\n"), Seat,
        uint32(Knockout), ViewTick, Phases[Phase], Bin, Scan.Progress, bRemote, bCarried, bSettled, bDrawn, Painted, Crc);
}
#endif

void FDisplayProbe::RecordObjects(const FMatchView& View, const FMatchCamera& Camera)
{
    if (bDone || Frames.IsEmpty() || LastFrame != GFrameCounter) { return; }
#if !UE_BUILD_SHIPPING && !UE_SERVER
    if (bTrackWholeCourt) { CourtMotion.Sample(uint32(Frames.Num() - 1), View, Camera); }
#endif
    auto& Frame = LatestFrame();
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
        LatestFrame().RequestedPose = RequestedSeconds;
        LatestFrame().UploadedPose = UploadedSeconds;
        LatestFrame().CompletedPose = CompletedSeconds;
        LatestFrame().PoseUploadStatus = UploadStatus;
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
            SampleSeconds = FMath::Clamp(SampleSeconds, 10., bStopAtFullTime ? 900. : 300.);
            bRequestCpuTrace = FParse::Param(FCommandLine::Get(), TEXT("SkirmballCpuTrace"));
            FParse::Value(FCommandLine::Get(), TEXT("SkirmballHitchTraceMs="), HitchThresholdMs);
            bCaptureRemoteScans = FParse::Param(FCommandLine::Get(), TEXT("SkirmballRescueImages"));
#if PLATFORM_WINDOWS
            bTrackViewportClocks = FParse::Param(FCommandLine::Get(), TEXT("SkirmballFrameClocks"));
#endif
            bTrackWholeCourt = FParse::Param(FCommandLine::Get(), TEXT("SkirmballCourtMotionTrace"));
            if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballReceptionTrace"))) { Reception.Enable(); }
            bSampleSwapChain = !FParse::Param(FCommandLine::Get(), TEXT("SkirmballEngineFramesOnly"));
            Frames.Reserve(FMath::CeilToInt(SampleSeconds * 125.));
        }
    }
    if (Output.IsEmpty() || bDone || GFrameCounter == LastFrame) { return; }
    LastFrame = GFrameCounter;
    const double Now = FrameStartedAt;
    int Foreground = -1;
#if PLATFORM_WINDOWS
    const auto GameWindow = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
    const auto NativeWindow = GameWindow ? GameWindow->GetNativeWindow() : nullptr;
    Foreground = NativeWindow && NativeWindow->GetOSWindowHandle() == ::GetForegroundWindow() ? 1 : 0;
    if (!Foreground)
    {
        if (First != 0)
        {
            UE_LOG(LogTemp, Display, TEXT("Skirmball display trace interrupted by focus loss after %d frames"), Frames.Num());
            Frames.Empty();
            CourtMotion.Reset();
            PatientSamples.Reset();
            DeliverySeat = INDEX_NONE;
            DeliveryExposure = 0;
            for (auto& Stage : PatientStages) { Stage = {}; }
            for (auto& Rig : Rigs) { Rig = FRigTrace{}; }
            First = Previous = 0.;
        }
        WindowOrigin = 0.;
        return;
    }
#endif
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
#if PLATFORM_WINDOWS
        if (bTrackViewportClocks && GameWindow) { ViewportClocks.Start(GameWindow.ToSharedRef(), SampleSeconds); }
#endif
        UE_LOG(LogTemp, Display, TEXT("Skirmball display trace started"));
        return;
    }
#if PLATFORM_WINDOWS && UE_TRACE_ENABLED
    if (bRequestCpuTrace && Now - First >= 5.)
    {
        bRequestCpuTrace = false;
        if (!FTraceAuxiliary::IsConnected())
        {
            bOwnsCpuTrace = FTraceAuxiliary::Start(FTraceAuxiliary::EConnectionType::File, *(Output + TEXT(".utrace")), TEXT("cpu,frame,bookmark"));
        }
    }
    if (bOwnsCpuTrace)
    {
        const double TraceAge = Now - First - 5.;
        const float FrameMs = float((Now - Previous) * 1000.);
        if (HitchThresholdMs > 0.f && TraceAge >= 1. && FrameMs >= HitchThresholdMs && StopTraceAt == 0.)
        {
            TRACE_BOOKMARK(TEXT("Skirmball measured frame %llu, %.3f ms"), GFrameCounter, FrameMs);
            UE_LOG(LogTemp, Display, TEXT("Skirmball trace hitch frame=%llu elapsed=%.6f interval_ms=%.4f"), GFrameCounter, Now - First, FrameMs);
            StopTraceAt = Now + .35;
        }
        const bool bFinished = HitchThresholdMs > 0.f
            ? StopTraceAt > 0. && Now >= StopTraceAt
            : TraceAge >= 6.;
        if (bFinished || Now - First >= SampleSeconds || (bStopAtFullTime && bFullTime))
        {
            FTraceAuxiliary::Stop();
            bOwnsCpuTrace = false;
        }
    }
#endif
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
            if (Frames.IsEmpty())
            {
                BOOL Exclusive = false;
                const HRESULT Status = Chain->GetFullscreenState(&Exclusive, nullptr);
                UE_LOG(LogTemp, Display, TEXT("Skirmball display mode slate=%d dxgi_exclusive=%d width=%d height=%d"),
                       int(Window->GetWindowMode()), SUCCEEDED(Status) ? int(Exclusive) : -1, Width, Height);
            }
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
#if PLATFORM_WINDOWS
    Sample.DrawCalls = GNumDrawCallsRHI[0];
    Sample.GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
    Sample.GameWaitMs = FPlatformTime::ToMilliseconds(GGameThreadWaitTime);
    Sample.RenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
    Sample.RenderWaitMs = FPlatformTime::ToMilliseconds(GRenderThreadWaitTime);
    Sample.RhiMs = FPlatformTime::ToMilliseconds(GRHIThreadTime);
    Sample.SwapMs = FPlatformTime::ToMilliseconds(GSwapBufferTime);
    // The RHI reports completed work asynchronously. A missing sample stays absent from the distribution.
    static FRHIGPUFrameTimeHistory::FState GpuTiming;
    uint64 Cycles = 0;
    while (GpuTiming.PopFrameCycles(Cycles) != FRHIGPUFrameTimeHistory::EResult::Empty)
    {
        Sample.LatestGpuMs = float(FPlatformTime::ToMilliseconds64(Cycles));
    }
#endif
    Sample.Foreground = Foreground;
    Frames.AddElement(Sample);
    Previous = Now;
    if (Now - First < SampleSeconds && !(bStopAtFullTime && bFullTime)) { return; }
    bDone = true;
    FString Csv = TEXT("game_frame_ms,referee_tick,robots,projectiles,present_id,present_refresh,sync_refresh,sync_qpc,court_ready,rig_prepare_ms,dxgi_statistics_result,submitted_presents,requested_pose_s,uploaded_pose_s,pose_upload_status,view_tick,latest_tick,remote_seat,remote_x,remote_y,facing_x,facing_y,ball_x,ball_y,carrier,flight,charge,hud_time_100ns,motion_tick,completed_pose_s,visible_remote_mask,carrying_remote_mask,robot_id,robot_x,robot_y,shot_id,shot_x,shot_y,foreground,gait_horizon,owner_seat,owner_x,owner_y,owner_dash_travel,hud_draw_ms,roster_draw_ms,latest_gpu_ms,histogram_peak_ms,histogram_all_green,engine_game_ms,engine_game_wait_ms,engine_render_ms,engine_render_wait_ms,engine_rhi_ms,engine_swap_ms,draw_calls\n");
    for (const FFrame& Frame : Frames)
    {
        Csv += FString::Printf(TEXT("%.4f,%u,%d,%d,%u,%u,%u,%lld,%d,%.4f,%d,%u,%.6f,%.6f,%d,%.5f,%u,%d,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%d,%d,%d,%lld,%.5f,%.6f,%d,%d,%u,%.5f,%.5f,%u,%.5f,%.5f,%d,%.5f,%d,%.5f,%.5f,%.5f,%.4f,%.4f,%.4f,%.4f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d\n"), Frame.Milliseconds, Frame.Tick, Frame.Robots, Frame.Projectiles, Frame.Present, Frame.Refresh, Frame.Sync, Frame.SyncQpc, int(Frame.bCourtReady), Frame.RigPrepareMs, Frame.FrameStatsResult, Frame.Submitted, Frame.RequestedPose, Frame.UploadedPose, Frame.PoseUploadStatus, Frame.ViewTick, Frame.LatestTick, Frame.RemoteSeat, Frame.RemoteAt.X, Frame.RemoteAt.Y, Frame.Facing.X, Frame.Facing.Y, Frame.BallAt.X, Frame.BallAt.Y, Frame.Carrier, Frame.Flight, Frame.Charge, Frame.HudTime100ns, Frame.MotionTick, Frame.CompletedPose, Frame.VisibleRigs, Frame.CarryingRigs, Frame.RobotId, Frame.RobotAt.X, Frame.RobotAt.Y, Frame.ShotId, Frame.ShotAt.X, Frame.ShotAt.Y, Frame.Foreground, Frame.GaitHorizon, Frame.OwnerSeat, Frame.OwnerAt.X, Frame.OwnerAt.Y, Frame.OwnerDashTravel, Frame.HudMs, Frame.RosterMs, Frame.LatestGpuMs, Frame.HistogramPeakMs, int(Frame.HistogramPeakMs > 0.f && Frame.HistogramPeakMs <= 1000.f / 120.f),
            Frame.GameMs, Frame.GameWaitMs, Frame.RenderMs, Frame.RenderWaitMs, Frame.RhiMs, Frame.SwapMs, Frame.DrawCalls);
    }
    WriteRigSummary();
#if !UE_BUILD_SHIPPING && !UE_SERVER
    if (Reception.IsEnabled()) { Reception.Save(Output); }
#endif
#if PLATFORM_WINDOWS
    ViewportClocks.Finish(Output + TEXT("-clocks.csv"));
#endif
    if (bTrackWholeCourt)
    {
        const FString Table = TEXT("seat,knockout_tick,view_tick,phase,bin,scan,remote,carried,settled,body_drawn,painted_s,rig_crc\n") + PatientSamples;
        FFileHelper::SaveStringToFile(Table, *(Output + TEXT("-patients.csv")));
    }
    if (bTrackWholeCourt && !CourtMotion.Save(Output + TEXT("-court.bin")))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot save the visible court motion evidence for %s"), *Output);
    }
    const bool bSaved = FFileHelper::SaveStringToFile(Csv, *(Output + TEXT(".csv")));
    UE_LOG(LogTemp, Display, TEXT("Skirmball display probe %dx%d frames=%d saved=%d"), Width, Height, Frames.Num(), bSaved);
    FPlatformMisc::RequestExit(false);
#endif
}
