#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class AHUD;
class UCanvas;
class FReferenceCollector;
class UTexture2D;

struct FChallengerGroundMarker
{
    FVector2D Center;
    int32 LocalSeat;
    bool bHome;
    float Recovery;
};

class FChallengerMarkers
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void DrawGround(UCanvas& Canvas, float Scale, TConstArrayView<FChallengerGroundMarker> Markers) const;
    void DrawRecovery(AHUD& Hud, FVector2D Center, float Scale, float Strength) const;
    static FLinearColor TeamColor(bool Home);
    static FLinearColor SeatColor(int LocalSlot, bool Home);
    static float StatusDiameter(float MatchSeconds);
    void DrawCoverRing(AHUD& Hud, FVector2D Center, float Width, bool Home) const;
private:
    TObjectPtr<UTexture2D> Disc;
    TObjectPtr<UTexture2D> Ring;
};
