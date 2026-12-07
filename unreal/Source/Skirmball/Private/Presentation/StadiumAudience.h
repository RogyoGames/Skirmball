#pragma once
#include "CoreMinimal.h"

class UCanvas;
class UTexture2D;
struct FMatchFrame;

// The local stadium show owns the crowd clock and goal cues across every camera.
class FStadiumAudience
{
public:
    ~FStadiumAudience();
    void Load();
    void Collect(FReferenceCollector& Collector);
    void Draw(UCanvas& Canvas, const FMatchFrame& Match, FVector2D Center, float Scale, float Delta);
private:
    void* Library = nullptr;
    void* Show = nullptr;
    float* Buffer = nullptr;
    int (*Advance)(void*) = nullptr;
    void (*Destroy)(void*) = nullptr;
    int LastScorer = -1;
    uint32 LastGoal = 0;
    float Accumulated = 0;
    TObjectPtr<UTexture2D> Sheet;
};
