#pragma once
#include "CoreMinimal.h"

class UCanvas;
class FMaterialRenderProxy;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;
struct FMatchFrame;

class FStadiumLight
{
  public:
    void Load(UObject &Owner);
    void Collect(FReferenceCollector &Collector);
    const FMaterialRenderProxy* Audience(UTexture2D& Sheet, FVector2D Center, float Scale);
    void SetCues(const float *Cues);
    bool DrawCourt(UCanvas &Canvas, UTexture2D &Court, FVector2D Center, float Scale);
    bool DrawGoal(UCanvas &Canvas, UTexture2D &Markings, const FMatchFrame &Frame, FVector2D Center, float Scale, float GoalAge);
    bool DrawActor(UCanvas &Canvas, int Seat, UTexture2D &Texture, FVector2D Corner, float ScreenWidth, FVector2D World,
                   float Width);

  private:
    void DrawWorld(UCanvas &Canvas, UMaterialInstanceDynamic &Material, UTexture2D &Texture, FVector2D Position,
                   FVector2D Extent, FVector2D Center, float Scale, float Angle = 0.f);
    TObjectPtr<UTexture2D> Field, Stage, Head;
    TObjectPtr<UMaterialInstanceDynamic> CourtMaterial, GoalMaterial, AudienceMaterial;
    TObjectPtr<UMaterialInstanceDynamic> Heads[2], Actors[8];
    float HeadAngles[2]{};
    bool bReady = false;
};
