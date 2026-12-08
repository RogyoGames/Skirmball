#pragma once
#include "CoreMinimal.h"

namespace Skirmball { class FSportMatch; }
class AHUD;
class FReferenceCollector;
class UTexture2D;
struct FMatchView;

class FBallDrawing
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void Draw(AHUD& Hud, const FMatchView& MatchView, const Skirmball::FSportMatch* LocalMatch, FVector2D Origin, float Scale, float Fraction) const;
private:
    TObjectPtr<UTexture2D> Shell;
    TObjectPtr<UTexture2D> Disc;
};
