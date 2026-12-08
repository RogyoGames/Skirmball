#pragma once
#include "CoreMinimal.h"

class UCanvas;
class FStadiumLight;
class UTexture2D;
struct FMatchFrame;

// The local stadium show owns the crowd clock and goal cues across every camera.
class FStadiumAudience
{
public:
    ~FStadiumAudience();
    void Load();
    void Collect(FReferenceCollector& Collector);
    const float* AdvanceCues(const FMatchFrame& Match,float Delta);
    void Draw(UCanvas& Canvas, FStadiumLight& Light, FVector2D Center, float Scale);
private:
    void* Library = nullptr;
    void* Show = nullptr;
    float* Buffer = nullptr;
    int (*Advance)(void*) = nullptr;
    void (*Destroy)(void*) = nullptr;
    int LastScorer = -1;
    uint32 LastGoal = 0;
    double Accumulated = 0;
    TObjectPtr<UTexture2D> Sheet;
};
