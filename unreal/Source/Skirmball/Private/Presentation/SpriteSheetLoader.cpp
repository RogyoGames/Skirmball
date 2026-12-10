#include "SpriteSheetLoader.h"
#include "Async/Async.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

void Skirmball::LoadSpriteSheets(TConstArrayView<FString> Filenames, TArray<TObjectPtr<UTexture2D>>& Sheets)
{
    check(IsInGameThread());
    TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_LoadSpriteSheets);
    Sheets.Reset(Filenames.Num());
    if (Filenames.IsEmpty()) { return; }
    // The first import initializes the platform image decoder on the game thread.
    Sheets.Add(FImageUtils::ImportFileAsTexture2D(Filenames[0]));
    bool Parallel = FPlatformProcess::SupportsMultithreading() && FPlatformMisc::NumberOfCores() >= 3;
#if !UE_BUILD_SHIPPING
    Parallel &= !FParse::Param(FCommandLine::Get(), TEXT("SkirmballSerialSpriteLoad"));
#endif
    if (!Parallel)
    {
        for (int I = 1; I < Filenames.Num(); ++I) { Sheets.Add(FImageUtils::ImportFileAsTexture2D(Filenames[I])); }
        return;
    }
    const auto Decode = [](FString Filename) {
        return Async(EAsyncExecution::ThreadPool, [Path = MoveTemp(Filename)] {
            TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_DecodeSpriteSheet);
            FImage Image;
            if (!FImageUtils::LoadImage(*Path, Image)) { UE_LOG(LogTemp, Error, TEXT("Cannot decode Skirmball sprite sheet %s"), *Path); }
            return Image;
        });
    };
    // Two in-flight decoded sheets bound startup memory. Only the game thread creates texture objects.
    TFuture<FImage> Pending[2];
    for (int I = 1; I < FMath::Min(Filenames.Num(), 3); ++I) { Pending[(I-1) % 2] = Decode(Filenames[I]); }
    for (int I = 1; I < Filenames.Num(); ++I)
    {
        auto& Slot = Pending[(I-1) % 2];
        FImage Image = Slot.Get();
        if (I + 2 < Filenames.Num()) { Slot = Decode(Filenames[I+2]); }
        Sheets.Add(Image.RawData.IsEmpty() ? nullptr : FImageUtils::CreateTexture2DFromImage(Image));
    }
}
