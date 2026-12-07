#pragma once
#include "CoreMinimal.h"

class AHUD;
class FReferenceCollector;
class UTexture2D;
struct FMatchFrame;

class FFleetDrawing
{
public:
    UTexture2D* Portrait(int Role, FBox2f& UV, FVector2D& Size) const;
    void Load();
    void Collect(FReferenceCollector& Collector);
    void Draw(AHUD& Hud, const FMatchFrame& Frame, FVector2D Center, float Scale) const;
private:
    TArray<TObjectPtr<UTexture2D>> Sheets;
    TObjectPtr<UTexture2D> Medic;
};
