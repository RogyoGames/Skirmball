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
    static FLinearColor TeamColor(bool Home);
    static FLinearColor SeatColor(int LocalSlot, bool Home);
    static float StatusDiameter(float MatchSeconds);
    void DrawSelection(AHUD& Hud, FVector2D Center, float Scale, float MatchTime, bool Target, bool Receiver) const;
    void DrawStatus(AHUD& Hud, FVector2D Center, float Width, bool Home, bool Healing) const;
private:
    TObjectPtr<UTexture2D> Lock;
    TObjectPtr<UTexture2D> Disc;
    TObjectPtr<UTexture2D> Ring;
};
