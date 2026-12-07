#include "DisplayProbe.h"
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

void FDisplayProbe::Sample(double FrameStartedAt, uint32 Tick, int Robots, int Projectiles, int Width, int Height, bool bCourtReady)
{
#if !(UE_BUILD_SHIPPING || UE_SERVER)
    if (!bInitialized)
    {
        bInitialized = true;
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
    if (Now - WindowOrigin < WarmupSeconds) { return; }
    if (First == 0) { First = Previous = Now; return; }
    FFrame Sample {(Now - Previous)*1000.0, Tick, Robots, Projectiles, 0, 0, 0, 0,
        bCourtReady, (FPlatformTime::Seconds()-FrameStartedAt)*1000., -1, 0};
#if PLATFORM_WINDOWS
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
    if (bCaptureImage && !bCaptured && Now - First >= 5)
    {
        bCaptured = true;
        FScreenshotRequest::RequestScreenshot(Output + TEXT(".png"), false, false);
    }
    if (Now - First < SampleSeconds) { return; }
    bDone = true;
    FString Csv = TEXT("game_frame_ms,referee_tick,robots,projectiles,present_id,present_refresh,sync_refresh,sync_qpc,court_ready,rig_prepare_ms,dxgi_statistics_result,submitted_presents\n");
    for (const FFrame& Frame : Frames)
    {
        Csv += FString::Printf(TEXT("%.4f,%u,%d,%d,%u,%u,%u,%lld,%d,%.4f,%d,%u\n"), Frame.Milliseconds, Frame.Tick, Frame.Robots, Frame.Projectiles, Frame.Present, Frame.Refresh, Frame.Sync, Frame.SyncQpc, int(Frame.bCourtReady), Frame.RigPrepareMs, Frame.FrameStatsResult, Frame.Submitted);
    }
    const bool bSaved = FFileHelper::SaveStringToFile(Csv, *(Output + TEXT(".csv")));
    UE_LOG(LogTemp, Display, TEXT("Skirmball display probe %dx%d frames=%d saved=%d"), Width, Height, Frames.Num(), bSaved);
    FPlatformMisc::RequestExit(false);
#endif
}
