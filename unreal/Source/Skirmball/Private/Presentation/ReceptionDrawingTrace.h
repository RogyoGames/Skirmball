#pragma once

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "CoreMinimal.h"

class FReceptionDrawingTrace
{
public:
    void Enable() { bEnabled = true; }
    bool IsEnabled() const { return bEnabled; }
    void Schedule(int Seat, const float* Channels, int Count, bool Reset);
    void Observe(int Seat, float PaintedTime, const TArray<uint8>* Pixels, bool Down, bool Delivering, int32 PaintedInput);
    void Save(const FString& Prefix) const;

private:
    struct FRequest
    {
        int32 Seat;
        int32 Reset;
        float Channels[32];
    };
    struct FExposure
    {
        int32 RequestIndex;
        int32 PaintedInput;
        int32 Seat;
        float Time;
        TArray<uint8> Pixels;
    };
    struct FBoundary
    {
        float LastTime = -1.f, WorstTime = -1.f;
        int32 Uploads = 0, Touching = 0, MaxEdgePixels = 0;
        int32 LiveEdges = 0, FallenEdges = 0, DeliveryEdges = 0;
        TArray<uint8> WorstPixels;
    };
    FBoundary Boundaries[8];
    void CheckBoundary(int Seat, float Time, const TArray<uint8>& Pixels, bool Down, bool Delivering);
    TArray<FRequest> Requests;
    TArray<FExposure> Exposures;
    TArray<int32, TInlineAllocator<24>> Pending[8];
    uint8 CapturedPhases[2]{};
    bool bEnabled = false;
};
#endif
