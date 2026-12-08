#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"

class UTexture2D;

// One renderer per viewport. The match referee never constructs a drawing worker.
class FChallengerDrawing
{
public:
    FChallengerDrawing(const TCHAR* Filename = TEXT("Challenger.txt"), int32 TextureSide = Side, float Density = PixelsPerMeter);
    ~FChallengerDrawing();
    bool HasFailed() const { return Program.IsEmpty() || bWorkerFailed; }
    bool Queue(int Seat, const float (&Channels)[32], bool bVisible = true);
    bool QueueRemote(int Seat, const float* Channels, int Count, float DisplaySeconds, bool bVisible, bool bReset);
    bool Present(int Seat, UTexture2D& Target, FVector2D& BallSocket, float DisplaySeconds = MAX_flt);
    bool Draw(int Seat, const float (&Channels)[32], UTexture2D& Target, FVector2D& BallSocket);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    const TArray<uint8>* UploadedPixels(int Seat, float& SimulationTime) const;
    float LatestCompleted(int Seat) const { return Instances[Seat].CompletedTime; }
    bool CarriesBall(int Seat) const { return Instances[Seat].bHolding; }
    int UploadStatus(int Seat) const { return Instances[Seat].LastUploadStatus; }
#endif
    static constexpr int Side = 173;
    static constexpr float PixelsPerMeter = 52.f;

private:
    struct FUpload;
    struct FInstance
    {
        void* Worker = nullptr;
        bool bHasFrame = false;
        bool bLoadingStarted = false;
        bool bVisible = false;
#if !UE_BUILD_SHIPPING && !UE_SERVER
        float PaintedAt = -1.f, CompletedTime = -1.f;
        bool bHolding = false;
        int LastUploadStatus = 0; // 0: all upload buffers pending, 1: waiting for raster, 2: new pixels submitted.
        const FUpload* LastUpload = nullptr;
#endif
        TFuture<void*> Loading;
        TSharedPtr<FUpload, ESPMode::ThreadSafe> Uploads[3];
    };
    bool PrepareWorker(int Seat, bool bVisible);
    const int32 TextureSide;
    const float Density;
    void* Library = nullptr;
    void* Skia = nullptr;
    void* (*Create)(const char*, int, float) = nullptr;
    void (*SetVisible)(void*, int) = nullptr;
    void (*Submit)(void*, const float*, int, const float*, float) = nullptr;
    int (*Exchange)(void*, const float*, const float*, float, float*, const void**) = nullptr;
    void (*Schedule)(void*, const float*, int, float, int) = nullptr;
    int (*TakeScheduled)(void*, float, float*, const void**, float*, int*) = nullptr;
    void (*Destroy)(void*) = nullptr;
    bool bWorkerFailed = false;
    TArray<uint8> Program;
    FInstance Instances[8];
};
