#pragma once

#include "GameFramework/HUD.h"
#include "ChallengerDrawing.h"
#include "ChallengerMarkers.h"
#include "FleetDrawing.h"
#include "DisplayProbe.h"
#include "MatchCamera.h"
#include "StadiumDrawing.h"
#include "BallDrawing.h"
#include "StadiumAudience.h"
#include "LockerDrawing.h"
#include "ArenaHud.generated.h"

UCLASS()
class AArenaHud : public AHUD
{
    GENERATED_BODY()
public:
    const FFleetDrawing& FleetArt() const { return Fleet; }
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    FVector2D ScreenToCourt(FVector2D Pixel) const { return Camera.ScreenToCourt(Pixel); }
    static AArenaHud* SharedViewport(const APlayerController& Controller);
    static void AddReferencedObjects(UObject* Object, FReferenceCollector& Collector);
private:
    bool OwnsSharedViewport() const;
    void InitializePresentation();
    TSharedPtr<FChallengerDrawing> Drawing;
    TSharedPtr<FChallengerDrawing> FieldDrawing;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> FieldTextures;
    void DrawDefenceField(int Seat, const struct FChallengerGesture& Gesture, FVector2D Center, float Scale, float MatchTime);
    FDisplayProbe Probe;
#if !UE_BUILD_SHIPPING && !UE_SERVER
    FString MotionReviewPath;
    uint32 NextMotionCapture = 0;
    int32 MotionSamples = 0;
    FString HealingReviewPath;
    bool HasHealingSample = false;
    bool PreviousHealing = false;
    bool CapturedSustain = false;
    uint32 HealingBegan = 0;
    void CaptureHealing(uint32 Tick, FVector2D Center, float Diameter, bool Active, int OwnerSeat);
    void CaptureMotion(uint32 Tick, FVector2D Corner, double Width, int Seat);
#endif
    FMatchCamera Camera;
    FChallengerMarkers Markers;
    FFleetDrawing Fleet;
    FStadiumDrawing Stadium;
    FStadiumAudience Audience;
    FLockerDrawing Lockers;
    FVector2D BallSockets[8] {};
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> RigTextures;
    UTexture2D* LoadArt(const TCHAR* Filename);
    UPROPERTY() TObjectPtr<UTexture2D> Court;
    bool PrepareChallengers(const class AMatchState& State, FVector2D (&Positions)[8]);
    FBallDrawing MatchBall;
    bool bDiagnostics = false;
    UPROPERTY() TObjectPtr<UTexture2D> Markings;
};
