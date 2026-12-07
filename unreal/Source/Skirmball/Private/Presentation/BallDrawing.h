#pragma once
#include "CoreMinimal.h"

class AHUD;
class FReferenceCollector;
class UTexture2D;
struct FMatchFrame;

class FBallDrawing
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void Draw(AHUD& Hud, const FMatchFrame& Frame, FVector2D Origin, float Scale) const;
private:
    TObjectPtr<UTexture2D> Shell;
    TObjectPtr<UTexture2D> Disc;
};
