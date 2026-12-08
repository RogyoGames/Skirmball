#pragma once
#include "CoreMinimal.h"

namespace Skirmball { class FSportMatch; }
class AHUD;
class FReferenceCollector;
class UTexture2D;
struct FMatchFrame;

// Render-time interpolation of arena fixtures. The referee owns goal and gate events.
class FStadiumDrawing
{
public:
    void Load();
    void ToggleHatch(int Index) { HatchRequested[Index] = !HatchRequested[Index]; }
    void Collect(FReferenceCollector& Collector);
    void Draw(AHUD& Hud, const FMatchFrame& Frame, FVector2D Center, float Scale, float Delta, const Skirmball::FSportMatch* Local, float GoalAge);
private:
    TArray<TObjectPtr<UTexture2D>> Doors;
    TArray<TObjectPtr<UTexture2D>> Nets;
    TObjectPtr<UTexture2D> Lift;
    TObjectPtr<UTexture2D> Hatch;
    bool HatchRequested[4] {};
    float HatchTravel[4] {};
    float Open[6] {};
};
