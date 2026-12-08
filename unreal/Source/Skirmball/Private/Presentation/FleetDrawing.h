#pragma once
#include "CoreMinimal.h"

namespace Skirmball { class FStadiumFleet; }
class AHUD;
class FReferenceCollector;
class UTexture2D;
struct FMatchView;

class FFleetDrawing
{
public:
    UTexture2D* Portrait(int Role, FBox2f& UV, FVector2D& Size) const;
    void Load();
    void Collect(FReferenceCollector& Collector);
    void Draw(AHUD& Hud, const FMatchView& MatchView, const Skirmball::FStadiumFleet* LocalFleet, FVector2D Center, float Scale, float Fraction) const;
private:
    TArray<TObjectPtr<UTexture2D>> Sheets;
    TObjectPtr<UTexture2D> Medic;
};
