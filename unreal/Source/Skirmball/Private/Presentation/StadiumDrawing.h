#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

namespace Skirmball { class FSportMatch; }
class FStadiumLight;
class UCanvas;
class FReferenceCollector;
class UTexture2D;
struct FMatchFrame;

// Render-time interpolation of arena fixtures. The referee owns goal and gate events.
class FStadiumDrawing
{
public:
    static FLinearColor RestartColor(const FMatchFrame& Frame);
    void Load();
    void DrawFleetShutters(UCanvas& Canvas, FVector2D Center, float Scale) const;
    void DrawLockerShutters(UCanvas& Canvas, FVector2D Center, float Scale) const;
    void DrawLockerGate(UCanvas& Canvas, FVector2D Origin, float Scale, int Team) const;
    void DrawShutter(UCanvas& Canvas, FVector2D Origin, float Scale, int Gate) const;
    void Collect(FReferenceCollector& Collector);
    void Draw(UCanvas& Canvas, const FMatchFrame& Frame, FVector2D Center, float Scale, float Delta, const Skirmball::FSportMatch* Local,
              float GoalAge, float StockAge, float FinishAge, FStadiumLight& Light);
private:
    void DrawGate(UCanvas& Canvas, FVector2D Origin, float Scale, int Gate, FStadiumLight* Light) const;
    void DrawLockerSignal(UCanvas& Canvas, FVector2D Origin, float Scale, int Team) const;
    FLinearColor Tint = FLinearColor::White;
    TArray<TObjectPtr<UTexture2D>> Doors;
    TArray<TObjectPtr<UTexture2D>> Nets;
    TObjectPtr<UTexture2D> Lift, RestartCircle, RestartLeds, ReturnChevrons;
    TArray<TObjectPtr<UTexture2D>> Approaches;
    TArray<TObjectPtr<UTexture2D>> Shutters;
    TArray<TObjectPtr<UTexture2D>> LockerSignals;
    FIntPoint SignalGrid {};
    int32 IntroSamples = 0, LoopSamples = 0, CurrentSample = 0, WinningTeam = -1;
    float SignalHz = 0.f, FadeIn = 0.f, FadeOut = 0.f, SignalOpacity = 0.f;
    float Open[6] {};
};
