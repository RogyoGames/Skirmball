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
    bool Draw(int Seat, const float (&Channels)[32], UTexture2D& Target, FVector2D& BallSocket);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    const TArray<uint8>* UploadedPixels(int Seat, float& SimulationTime) const;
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
#if !UE_BUILD_SHIPPING && !UE_SERVER
        float PaintedAt = -1.f;
        const FUpload* LastUpload = nullptr;
#endif
        TFuture<void*> Loading;
        TSharedPtr<FUpload, ESPMode::ThreadSafe> Uploads[3];
    };
    const int32 TextureSide;
    const float Density;
    void* Library = nullptr;
    void* Skia = nullptr;
    void* (*Create)(const char*, int, float) = nullptr;
    int (*Exchange)(void*, const float*, const float*, float, float*, const void**) = nullptr;
    void (*Destroy)(void*) = nullptr;
    bool bWorkerFailed = false;
    TArray<uint8> Program;
    FInstance Instances[8];
};
