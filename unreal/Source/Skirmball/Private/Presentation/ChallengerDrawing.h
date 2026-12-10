#pragma once

#include "CoreMinimal.h"
#include "StadiumLibrary.h"
#include "../Match/ChallengerPose.h"
#include "Async/Future.h"
#include "UObject/WeakObjectPtr.h"

class UTexture2D;
struct FChallengerRasterSample;

// One renderer per viewport. The match referee never constructs a drawing worker.
class FChallengerDrawing
{
public:
    FChallengerDrawing(const TCHAR* Filename = TEXT("Challenger.txt"), int32 TextureSide = Side, float Density = PixelsPerMeter);
    ~FChallengerDrawing();
    bool HasFailed() const { return Program.IsEmpty() || bWorkerFailed; }
    bool Queue(int Seat, const float (&Channels)[32], bool bVisible = true);
    bool QueueRemote(int Seat, const float* Channels, int Count, float DisplaySeconds, bool bVisible, bool bReset);
    bool Present(int Seat, UTexture2D& Target, Skirmball::FChallengerSockets& PoseSockets, float DisplaySeconds = MAX_flt);
    float PaintedSeconds(int Seat) const { return Instances[Seat].PaintedAt; }
    float TransparentUVInset(int Seat) const
    {
        const int32 Extent = Instances[Seat].LastPaintedExtent;
        // Keep a clear texel on all four sides. Material tiles store UVs as half floats.
        // On this grid both the inset and its complement are exact for both Canvas paths.
        if (Extent <= 0) { return 0.f; }
        constexpr int32 UVGrid = 2048;
        const int32 ClearTexels = FMath::Max(0, (TextureSide - Extent) / 2 - 1);
        return float(ClearTexels * UVGrid / TextureSide) / UVGrid;
    }
    bool DrawEffect(int Seat, const float (&Channels)[32], UTexture2D& Target);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    const TArray<uint8>* UploadedPixels(int Seat, float& SimulationTime) const;
    float LatestCompleted(int Seat) const { return Instances[Seat].CompletedTime; }
    bool CarriesBall(int Seat) const { return Instances[Seat].bHolding; }
    int32 PaintedInputIndex(int Seat) const { return Instances[Seat].PaintedInput; }
    int UploadStatus(int Seat) const { return Instances[Seat].LastUploadStatus; }
#endif
    // The approved player draws a 424-texel square at 52 texels per metre, including extended limbs.
    static constexpr int Side = 424;
    static constexpr float PixelsPerMeter = 52.f;

private:
    struct FUpload;
    struct FInstance
    {
        void* Worker = nullptr;
        bool bHasFrame = false;
        bool bLoadingStarted = false;
        bool bVisible = false;
        float PaintedAt = -1.f;
        TWeakObjectPtr<UTexture2D> LastPaintedTarget;
        int32 LastPaintedExtent = 0;
        TWeakObjectPtr<UTexture2D> LastEffectTarget;
        float LastEffectInputs[31] {};
#if !UE_BUILD_SHIPPING && !UE_SERVER
        float CompletedTime = -1.f;
        bool bHolding = false;
        int LastUploadStatus = 0; // 0: all upload buffers pending, 1: waiting for raster, 2: new pixels submitted.
        int32 PaintedInput = -1;
        float NextServiceReport = 0.f;
        const FUpload* LastUpload = nullptr;
#endif
        TFuture<void*> Loading;
        TSharedPtr<FUpload, ESPMode::ThreadSafe> Uploads[3];
    };
    bool PrepareWorker(int Seat, bool bVisible);
    const int32 TextureSide;
    const float Density;
    FStadiumLibrary Skia;
    FStadiumLibrary Library;
    void* (*Create)(const char*, int, float) = nullptr;
    void (*SetVisible)(void*, int) = nullptr;
    void (*Submit)(void*, const float*, int, const float*, float) = nullptr;
    int (*Exchange)(void*, const float*, const float*, float, float*, const void**) = nullptr;
    void (*Schedule)(void*, const float*, int, float, int) = nullptr;
    int (*TakeScheduled)(void*, float, float*, const void**, float*, int*) = nullptr;
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING && !UE_SERVER
    int (*ReadRasterSample)(void*, FChallengerRasterSample*) = nullptr;
    void (*ReadRasterService)(const void*, int*, float*) = nullptr;
    int (*TraceInputs)(void*, const TCHAR*) = nullptr;
    int (*ReadInputIndex)(const void*) = nullptr;
    FString InputTracePrefix;
#endif
    int (*ReadExtent)(const void*) = nullptr;
    void (*Destroy)(void*) = nullptr;
    bool bWorkerFailed = false;
    TArray<uint8> Program;
    FInstance Instances[8];
};
