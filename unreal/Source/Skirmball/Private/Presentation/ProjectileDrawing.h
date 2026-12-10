#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class UTexture2D;
class FCombatFieldDrawing;
struct FCombatFieldView;
class FReferenceCollector;

class FProjectileDrawing
{
public:
    void Load(FCombatFieldDrawing& Field);
    void Collect(FReferenceCollector& Collector);
    void Draw(const FCombatFieldView& Field, FVector2D At, float Scale, int Team, int Style, float Angle,
              float Age, float Radius, float Life, float Opacity = 1.f) const;
private:
    TObjectPtr<UTexture2D> Sheet;
};
