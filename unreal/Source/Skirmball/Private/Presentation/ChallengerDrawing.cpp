#include "ChallengerDrawing.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "Async/Async.h"

struct FChallengerDrawing::FUpload
{
    TArray<uint8> Pixels;
    FUpdateTextureRegion2D Region;
    TAtomic<bool> Busy {false};
    explicit FUpload(int32 Size) : Region(0, 0, 0, 0, Size, Size) { Pixels.SetNumUninitialized(Size * Size * 4); }
};

FChallengerDrawing::FChallengerDrawing(const TCHAR* Filename, int32 Size, float TexelsPerMeter)
    : TextureSide(Size), Density(TexelsPerMeter)
{
#if PLATFORM_WINDOWS && !UE_SERVER
    const FString Location = FPaths::Combine(FPlatformProcess::BaseDir(), TEXT("SkirmballDrawing"));
    // Editor binaries live in the engine directory; keep the local SDK fallback at the module boundary.
    const FString Local = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("ThirdParty/ChallengerDrawing/Win64"));
    const FString Folder = FPaths::FileExists(Location / TEXT("ChallengerDrawing.dll")) ? Location : Local;
    Skia = FPlatformProcess::GetDllHandle(*(Folder / TEXT("libSkiaSharp.dll")));
    Library = FPlatformProcess::GetDllHandle(*(Folder / TEXT("ChallengerDrawing.dll")));
    if (Library)
    {
        Create = reinterpret_cast<decltype(Create)>(FPlatformProcess::GetDllExport(Library, TEXT("IlsCreate")));
        SetVisible = reinterpret_cast<decltype(SetVisible)>(FPlatformProcess::GetDllExport(Library, TEXT("IlsSetVisible")));
        Submit = reinterpret_cast<decltype(Submit)>(FPlatformProcess::GetDllExport(Library, TEXT("IlsSubmit")));
        Exchange = reinterpret_cast<decltype(Exchange)>(FPlatformProcess::GetDllExport(Library, TEXT("IlsExchange")));
        Schedule = reinterpret_cast<decltype(Schedule)>(FPlatformProcess::GetDllExport(Library, TEXT("SkirmballSchedulePoses")));
        TakeScheduled = reinterpret_cast<decltype(TakeScheduled)>(FPlatformProcess::GetDllExport(Library, TEXT("SkirmballTakePose")));
        Destroy = reinterpret_cast<decltype(Destroy)>(FPlatformProcess::GetDllExport(Library, TEXT("IlsDestroy")));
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
    if (Library) { FPlatformProcess::FreeDllHandle(Library); }
    if (Skia) { FPlatformProcess::FreeDllHandle(Skia); }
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
    Schedule(Instances[Seat].Worker, Channels, Count, DisplaySeconds, bReset ? 1 : 0);
    return true;
}

bool FChallengerDrawing::Present(int Seat, UTexture2D& Target, FVector2D& BallSocket, float DisplaySeconds)
{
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
        FMemory::Memcpy(Slot->Pixels.GetData(), Pixels, Slot->Pixels.Num());
        BallSocket = FVector2D(Sockets[0], Sockets[1]);
#if !UE_BUILD_SHIPPING && !UE_SERVER
        Instance.LastUploadStatus = 2;
        Instance.PaintedAt = Sockets[7];
        Instance.bHolding = Holding != 0;
        Instance.LastUpload = Slot.Get();
#endif
        Target.UpdateTextureRegions(0, 1, &Slot->Region, TextureSide * 4, 4, Slot->Pixels.GetData(),
            [KeepAlive = Slot](uint8*, const FUpdateTextureRegion2D*) { KeepAlive->Busy.Store(false); });
        break;
    }
    return Instance.bHasFrame;
}

bool FChallengerDrawing::Draw(int Seat, const float (&Channels)[32], UTexture2D& Target, FVector2D& BallSocket)
{
    return Queue(Seat, Channels) && Present(Seat, Target, BallSocket);
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
const TArray<uint8>* FChallengerDrawing::UploadedPixels(int Seat, float& SimulationTime) const
{
    const FInstance& Instance = Instances[Seat];
    SimulationTime = Instance.PaintedAt;
    return Instance.LastUpload ? &Instance.LastUpload->Pixels : nullptr;
}
#endif
