#pragma once
#include "CoreMinimal.h"
#include "StadiumLightDirection.h"
#include "UObject/ObjectPtr.h"

class FReferenceCollector;

class UCanvas;
class FMaterialRenderProxy;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;
struct FMatchFrame;
struct FMatchView;
namespace Skirmball { class FSportMatch; }
struct FPatientScan;

class FStadiumLight
{
  public:
    void Load(UObject &Owner);
    FLinearColor FloorTint() const { return FloorColor; }
    bool ShowsGoalCircuits(const FMatchFrame& Frame, float GoalAge) const;
    void Collect(FReferenceCollector &Collector);
    const FMaterialRenderProxy* Audience(UTexture2D& Sheet, FVector2D Center, float Scale);
    void SetCues(const float* Cues, const FMatchView& View, const Skirmball::FSportMatch* Local, float MatchSeconds,
                 TConstArrayView<FVector2D> Positions, float Elapsed, float GoalAge);
    bool DrawCourt(UCanvas &Canvas, UTexture2D &Court, FVector2D Center, float Scale);
    void DrawApproachLamps(UCanvas& Canvas, FVector2D Center, float Scale, int Gate, float Opening);
    bool DrawGoal(UCanvas &Canvas, UTexture2D &Markings, const FMatchFrame &Frame, FVector2D Center, float Scale, float GoalAge);
    bool DrawActor(UCanvas &Canvas, int Seat, UTexture2D &Texture, FVector2D Corner, float ScreenWidth, FVector2D World,
                   float Width, const FPatientScan* Patient, float DownAge, bool Home, float UVInset);

  private:
    void DrawWorld(UCanvas &Canvas, UMaterialInstanceDynamic &Material, UTexture2D &Texture, FVector2D Position,
                   FVector2D Extent, FVector2D Center, float Scale, float Mode, float Angle = 0.f,
                   FLinearColor CueData = FLinearColor::Transparent, FLinearColor TeamColor = FLinearColor::Transparent,
                   float CentreRadius = 0.f);
    TObjectPtr<UTexture2D> Field, Stage, Head, BoundaryMask, ApproachLamps;
    TObjectPtr<UTexture2D> Circuits, Fixtures;
    TObjectPtr<UMaterialInstanceDynamic> CourtMaterial, GoalMaterial, AudienceMaterial;
    TObjectPtr<UMaterialInstanceDynamic> Heads[2], Actors[8], ApproachMaterials[4];
    FLinearColor FloorColor = FLinearColor::White;
    float HeadAngles[2]{};
    bool bReady = false;
    FStadiumLightDirection Direction;
};
