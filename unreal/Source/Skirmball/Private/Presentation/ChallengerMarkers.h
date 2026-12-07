#pragma once
#include "CoreMinimal.h"

class AHUD;
class FReferenceCollector;
class UTexture2D;

class FChallengerMarkers
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void DrawGround(AHUD& Hud, FVector2D Center, float Scale, int LocalSeat, bool Home) const;
    void DrawCover(AHUD& Hud, FVector2D Center, float Scale, bool Home, float Time) const;
private:
    TObjectPtr<UTexture2D> Disc;
    TObjectPtr<UTexture2D> Ring;
};
