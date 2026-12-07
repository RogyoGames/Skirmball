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
        Exchange = reinterpret_cast<decltype(Exchange)>(FPlatformProcess::GetDllExport(Library, TEXT("IlsExchange")));
        Destroy = reinterpret_cast<decltype(Destroy)>(FPlatformProcess::GetDllExport(Library, TEXT("IlsDestroy")));
    }
    if (!Create || !Exchange || !Destroy || !FFileHelper::LoadFileToArray(Program, *(FPaths::ProjectContentDir() / TEXT("StadiumMedia") / Filename)))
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

bool FChallengerDrawing::Draw(int Seat, const float (&Channels)[32], UTexture2D& Target, FVector2D& BallSocket)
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
    float Sockets[9] {};
    const void* Pixels = nullptr;
    const int Result = Exchange(Instance.Worker, Channels, nullptr, 1.f, Sockets, &Pixels);
    if (Result < 0) { bWorkerFailed = true; return false; }
    if (Pixels)
    {
        BallSocket = FVector2D(Sockets[0], Sockets[1]);
        for (auto& Slot : Instance.Uploads)
        {
            if (Slot->Busy.Exchange(true)) { continue; }
            Instance.bHasFrame = true;
            FMemory::Memcpy(Slot->Pixels.GetData(), Pixels, Slot->Pixels.Num());
#if !UE_BUILD_SHIPPING && !UE_SERVER
            Instance.PaintedAt = Sockets[7];
            Instance.LastUpload = Slot.Get();
#endif
            Target.UpdateTextureRegions(0, 1, &Slot->Region, TextureSide * 4, 4, Slot->Pixels.GetData(),
                [KeepAlive = Slot](uint8*, const FUpdateTextureRegion2D*) { KeepAlive->Busy.Store(false); });
            break;
        }
    }
    return Instance.bHasFrame;
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
const TArray<uint8>* FChallengerDrawing::UploadedPixels(int Seat, float& SimulationTime) const
{
    const FInstance& Instance = Instances[Seat];
    SimulationTime = Instance.PaintedAt;
    return Instance.LastUpload ? &Instance.LastUpload->Pixels : nullptr;
}
#endif
