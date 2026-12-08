#pragma once

#include "CoreMinimal.h"

struct FMatchView;
class AHUD;
class UCanvas;
class UTexture2D;
class FReferenceCollector;
namespace Skirmball
{
class FSportMatch;
}

class FCourtEffects
{
  public:
    void Load();
    void Collect(FReferenceCollector &Collector);
    void DrawGround(AHUD &Hud, const Skirmball::FSportMatch &Match, FVector2D Origin, float Scale, float Fraction) const;
    void DrawCombat(AHUD &Hud, const Skirmball::FSportMatch &Match, const FVector2D (&Players)[8], FVector2D Origin,
                    float Scale, float Fraction) const;
    void DrawGround(AHUD& Hud, const FMatchView& View, FVector2D Origin, float Scale) const;
    void DrawCombat(AHUD& Hud, const FMatchView& View, const FVector2D (&Players)[8], FVector2D Origin, float Scale) const;
    static void DrawDash(UCanvas &Canvas, FVector2D At, FVector2D Heading, float Distance, float Scale);

  private:
    void DrawShot(AHUD& Hud, FVector2D At, float Scale, int Team, int Style, float Angle, float Age, float Radius) const;
    void DrawImpact(AHUD& Hud, FVector2D At, float Scale, bool Blast, int Value, float Radius, float Age) const;
    void DrawMuzzle(AHUD& Hud, FVector2D At, FVector2D Sight, float Scale, float Age) const;
    void DrawFrame(AHUD &Hud, FName Name, float Age, FVector2D At, float Angle, FVector2D Size,
                   FLinearColor Tint) const;
    TArray<TObjectPtr<UTexture2D>> Pages;
    TMap<FName, int32> ClipByName;
    TObjectPtr<UTexture2D> Disc;
    TObjectPtr<UTexture2D> Ring;
};
