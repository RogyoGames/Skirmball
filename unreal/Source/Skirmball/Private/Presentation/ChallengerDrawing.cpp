#include "ChallengerDrawing.h"
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING && !UE_SERVER
#include "ChallengerRasterSample.h"
#endif
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RHITypes.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "Async/Async.h"

struct FChallengerDrawing::FUpload
{
    TArray<uint8> Pixels;
    FUpdateTextureRegion2D Region;
    TAtomic<bool> Busy {false};
    int32 StoredExtent = 0;
    explicit FUpload(int32 Size) : Region(0, 0, 0, 0, Size, Size) { Pixels.SetNumZeroed(Size * Size * 4); }

    void Copy(const uint8* Source, int32 SurfaceSide, int32 Extent, int32 PreviousTargetExtent)
    {
        // Each in-flight buffer can contain a different older pose. Clear its previous surround as well.
        const int32 CopySide = FMath::Max(StoredExtent, Extent);
        if (CopySide == SurfaceSide)
        {
            FMemory::Memcpy(Pixels.GetData(), Source, Pixels.Num());
        }
        else
        {
            const int32 First = (SurfaceSide - CopySide) / 2;
            for (int32 Row = First; Row < First + CopySide; ++Row)
            {
                const int32 Start = (Row * SurfaceSide + First) * 4;
                FMemory::Memcpy(Pixels.GetData() + Start, Source + Start, CopySide * 4);
            }
        }
        StoredExtent = Extent;
        const int32 DirtySide = FMath::Max(Extent, PreviousTargetExtent);
        const int32 First = (SurfaceSide - DirtySide) / 2;
        Region = FUpdateTextureRegion2D(First, First, First, First, DirtySide, DirtySide);
    }
};

FChallengerDrawing::FChallengerDrawing(const TCHAR* Filename, int32 Size, float TexelsPerMeter)
    : TextureSide(Size), Density(TexelsPerMeter)
{
#if PLATFORM_WINDOWS && !UE_SERVER
    if (Skia.Load(TEXT("libSkiaSharp.dll")) && Library.Load(TEXT("ChallengerDrawing.dll")))
    {
        Create = reinterpret_cast<decltype(Create)>(Library.Export(TEXT("IlsCreate")));
        SetVisible = reinterpret_cast<decltype(SetVisible)>(Library.Export(TEXT("IlsSetVisible")));
        Submit = reinterpret_cast<decltype(Submit)>(Library.Export(TEXT("IlsSubmit")));
        Exchange = reinterpret_cast<decltype(Exchange)>(Library.Export(TEXT("IlsExchange")));
        Schedule = reinterpret_cast<decltype(Schedule)>(Library.Export(TEXT("SkirmballSchedulePoses")));
        TakeScheduled = reinterpret_cast<decltype(TakeScheduled)>(Library.Export(TEXT("SkirmballTakePose")));
        ReadExtent = reinterpret_cast<decltype(ReadExtent)>(Library.Export(TEXT("SkirmballReadExtent")));
        Destroy = reinterpret_cast<decltype(Destroy)>(Library.Export(TEXT("IlsDestroy")));
#if !UE_BUILD_SHIPPING
        if (FCString::Strcmp(Filename, TEXT("Challenger.txt")) == 0 &&
            FParse::Param(FCommandLine::Get(), TEXT("SkirmballReceptionTrace")) &&
            FParse::Value(FCommandLine::Get(), TEXT("SkirmballDisplayProbe="), InputTracePrefix))
        {
            TraceInputs = reinterpret_cast<decltype(TraceInputs)>(Library.Export(TEXT("SkirmballTraceInputs")));
            ReadInputIndex = reinterpret_cast<decltype(ReadInputIndex)>(Library.Export(TEXT("SkirmballReadTraceIndex")));
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballRasterTimings")))
        {
            ReadRasterSample = reinterpret_cast<decltype(ReadRasterSample)>(Library.Export(TEXT("SkirmballReadRasterSample")));
            ReadRasterService = reinterpret_cast<decltype(ReadRasterService)>(Library.Export(TEXT("SkirmballRasterServiceStats")));
            UE_LOG(LogTemp, Display, TEXT("Skirmball raster timings available=%d"), ReadRasterSample != nullptr);
        }
#endif
    }
    if (!Create || !SetVisible || !Submit || !Exchange || !Schedule || !TakeScheduled || !Destroy || !FFileHelper::LoadFileToArray(Program, *(FPaths::ProjectContentDir() / TEXT("StadiumMedia") / Filename)))
    {
        UE_LOG(LogTemp, Error, TEXT("Challenger drawing runtime or source unavailable"));
        Program.Reset();
        return;
    }
    Program.Add(0);
#endif
}

FChallengerDrawing::~FChallengerDrawing()
{
    for (auto& Instance : Instances)
    {
        if (Instance.Loading.IsValid()) { Instance.Worker = Instance.Loading.Get(); }
        if (Instance.Worker) { Destroy(Instance.Worker); }
    }
}

bool FChallengerDrawing::PrepareWorker(int Seat, bool bVisible)
{
    if (Program.IsEmpty() || Seat < 0 || Seat >= UE_ARRAY_COUNT(Instances)) { return false; }
    auto& Instance = Instances[Seat];
    if (!Instance.Worker)
    {
        if (!Instance.bLoadingStarted)
        {
            Instance.bLoadingStarted = true;
            Instance.Loading = Async(EAsyncExecution::ThreadPool, [this]() { return Create(reinterpret_cast<const char*>(Program.GetData()), TextureSide, Density); });
            for (auto& Slot : Instance.Uploads) { Slot = MakeShared<FUpload, ESPMode::ThreadSafe>(TextureSide); }
        }
        if (!Instance.Loading.IsValid() || !Instance.Loading.IsReady()) { return false; }
        Instance.Worker = Instance.Loading.Get();
        Instance.Loading = {};
        if (!Instance.Worker) { bWorkerFailed = true; return false; }
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING && !UE_SERVER
        if (TraceInputs && !TraceInputs(Instance.Worker, *(InputTracePrefix + FString::Printf(TEXT("-painted-inputs-%d.bin"), Seat))))
        {
            UE_LOG(LogTemp, Error, TEXT("Cannot record executed Challenger inputs for seat %d"), Seat);
        }
#endif
    }
    if (Instance.bVisible != bVisible)
    {
        SetVisible(Instance.Worker, bVisible ? 1 : 0);
        Instance.bVisible = bVisible;
    }
    return true;
}

bool FChallengerDrawing::Queue(int Seat, const float (&Channels)[32], bool bVisible)
{
    if (!PrepareWorker(Seat, bVisible)) { return false; }
    Submit(Instances[Seat].Worker, Channels, 0, nullptr, 1.f);
    return true;
}

bool FChallengerDrawing::QueueRemote(int Seat, const float* Channels, int Count, float DisplaySeconds, bool bVisible, bool bReset)
{
    if (!PrepareWorker(Seat, bVisible)) { return false; }
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING && !UE_SERVER
    auto& Instance = Instances[Seat];
    if (ReadRasterService && DisplaySeconds >= Instance.NextServiceReport)
    {
        int Episodes = 0;
        float ActiveMs = 0.f;
        ReadRasterService(Instance.Worker, &Episodes, &ActiveMs);
        UE_LOG(LogTemp, Display, TEXT("Skirmball raster service seat=%d pose=%.6f episodes=%d active_ms=%.2f"), Seat, DisplaySeconds, Episodes, ActiveMs);
        Instance.NextServiceReport = DisplaySeconds + 5.f;
    }
    if (ReadRasterSample)
    {
        FChallengerRasterSample Sample;
        if (ReadRasterSample(Instances[Seat].Worker, &Sample) &&
            (Sample.DrawMs + Sample.CopyMs + Sample.PublishMs >= 16.f ||
             (DisplaySeconds - Sample.PoseSeconds >= .012f && Sample.WallMs() >= 16.f)))
        {
            UE_LOG(LogTemp, Display, TEXT("Skirmball slow raster seat=%d pose=%.6f display=%.6f queue_ms=%.3f draw_ms=%.3f copy_ms=%.3f publish_ms=%.3f cpu_ms=%.3f cycles=%llu"),
                Seat, Sample.PoseSeconds, DisplaySeconds, Sample.QueueMs, Sample.DrawMs, Sample.CopyMs,
                Sample.PublishMs, Sample.ThreadCpuMs, Sample.ThreadCycles);
        }
    }
#endif
    Schedule(Instances[Seat].Worker, Channels, Count, DisplaySeconds, bReset ? 1 : 0);
    return true;
}

bool FChallengerDrawing::Present(int Seat, UTexture2D& Target, Skirmball::FChallengerSockets& PoseSockets, float DisplaySeconds)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_PresentSprite);
    auto& Instance = Instances[Seat];
    if (!Instance.Worker) { return false; }
#if !UE_BUILD_SHIPPING && !UE_SERVER
    Instance.LastUploadStatus = 0;
#endif
    for (auto& Slot : Instance.Uploads)
    {
        if (Slot->Busy.Exchange(true)) { continue; }
        float Sockets[9] {};
        const void* Pixels = nullptr;
        float CompletedTime = -1.f;
        int Holding = 0;
        const int Result = DisplaySeconds == MAX_flt ? Exchange(Instance.Worker, nullptr, nullptr, 1.f, Sockets, &Pixels)
            : TakeScheduled(Instance.Worker, DisplaySeconds, Sockets, &Pixels, &CompletedTime, &Holding);
#if !UE_BUILD_SHIPPING && !UE_SERVER
        Instance.CompletedTime = CompletedTime;
#endif
        if (!Pixels)
        {
#if !UE_BUILD_SHIPPING && !UE_SERVER
            Instance.LastUploadStatus = 1;
#endif
            Slot->Busy.Store(false);
            if (Result < 0) { bWorkerFailed = true; return false; }
            break;
        }
        Instance.bHasFrame = true;
        const int32 Extent = ReadExtent ? ReadExtent(Instance.Worker) : TextureSide;
        const int32 PreviousExtent = Instance.LastPaintedTarget.Get() == &Target ? Instance.LastPaintedExtent : TextureSide;
        Slot->Copy(static_cast<const uint8*>(Pixels), TextureSide, Extent, PreviousExtent);
        Instance.LastPaintedExtent = Extent;
        Instance.LastPaintedTarget = &Target;
        PoseSockets = {{Sockets[0], Sockets[1]}, {Sockets[2], Sockets[3]}, {Sockets[4], Sockets[5]}, Sockets[7], static_cast<int>(Sockets[8])};
        Instance.PaintedAt = Sockets[7];
#if !UE_BUILD_SHIPPING && !UE_SERVER
        Instance.LastUploadStatus = 2;
        Instance.bHolding = Holding != 0;
        Instance.LastUpload = Slot.Get();
#if PLATFORM_WINDOWS
        if (ReadInputIndex) { Instance.PaintedInput = ReadInputIndex(Instance.Worker); }
#endif
#endif
        Target.UpdateTextureRegions(0, 1, &Slot->Region, TextureSide * 4, 4, Slot->Pixels.GetData(),
            [KeepAlive = Slot](uint8*, const FUpdateTextureRegion2D*) { KeepAlive->Busy.Store(false); });
        break;
    }
    return Instance.bHasFrame;
}

bool FChallengerDrawing::DrawEffect(int Seat, const float (&Channels)[32], UTexture2D& Target)
{
    if (Seat < 0 || Seat >= UE_ARRAY_COUNT(Instances)) { return false; }
    auto& Instance = Instances[Seat];
    // ChallengerEffects uses channel zero only to report completion. The remaining channels and
    // the authored program define every pixel, including deployment, direction and deflection.
    bool bChanged = Instance.LastEffectTarget.Get() != &Target ||
        FMemory::Memcmp(Instance.LastEffectInputs, Channels + 1, sizeof(Instance.LastEffectInputs)) != 0;
#if !UE_BUILD_SHIPPING
    static const bool bReviewDeployment = FParse::Param(FCommandLine::Get(), TEXT("SkirmballNetworkDeployment"));
    const bool bFirstGroundImage = bReviewDeployment && Channels[1] > 0 && !Instance.bHasFrame;
    if (bFirstGroundImage && !Instance.bLoadingStarted)
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball first ground image requested seat=%d slot=%d stamp=%.7f"), Seat, int32(Channels[1]), FPlatformTime::Seconds());
    }
    static const bool bPaintEveryFrame = FParse::Param(FCommandLine::Get(), TEXT("SkirmballAlwaysPaintEffects"));
    bChanged |= bPaintEveryFrame;
#endif
    if (bChanged)
    {
        if (!Queue(Seat, Channels)) { return false; }
        FMemory::Memcpy(Instance.LastEffectInputs, Channels + 1, sizeof(Instance.LastEffectInputs));
        Instance.LastEffectTarget = &Target;
    }
    // An earlier request can complete on this frame even if no input changed on this frame.
    Skirmball::FChallengerSockets UnusedSocket;
    const bool bReady = Present(Seat, Target, UnusedSocket);
#if !UE_BUILD_SHIPPING
    if (bReady && bFirstGroundImage)
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball first ground image ready seat=%d slot=%d stamp=%.7f"), Seat, int32(Channels[1]), FPlatformTime::Seconds());
    }
#endif
    return bReady;
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
const TArray<uint8>* FChallengerDrawing::UploadedPixels(int Seat, float& SimulationTime) const
{
    const FInstance& Instance = Instances[Seat];
    SimulationTime = Instance.PaintedAt;
    return Instance.LastUpload ? &Instance.LastUpload->Pixels : nullptr;
}
#endif
