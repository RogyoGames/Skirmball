#pragma once

#include "GameFramework/HUD.h"
#include "ChallengerDrawing.h"
#include "ChallengerMarkers.h"
#include "FleetDrawing.h"
#include "DisplayProbe.h"
#include "MatchCamera.h"
#include "MatchSound.h"
#include "StadiumDrawing.h"
#include "BallDrawing.h"
#include "CourtEffects.h"
#include "StadiumLight.h"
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
    TSharedPtr<FChallengerDrawing> FieldDrawings[3];
    void DrawCapacity(int Seat, int Slot, const float (&Channels)[32], FVector2D Center, float Scale);
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> FieldTextures;
    void DrawDefenceField(int Seat, const struct FChallengerGesture& Gesture, FVector2D Center, float Scale, float MatchTime);
    struct FDefenceOpening
    {
        float Shield = 0.f, Reflector = 0.f, Time = -1.f;
    };
    FDefenceOpening Defence[8];
    FDisplayProbe Probe;
#if !UE_BUILD_SHIPPING && !UE_SERVER
    int TracedRemoteSeat = INDEX_NONE;
    FString GoalReviewDirectory;
    int32 GoalReviewStage = 0;
    void CaptureGoal(const Skirmball::FSportMatch& Match);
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
    FMatchSound Sound;
    FChallengerMarkers Markers;
    FFleetDrawing Fleet;
    FStadiumDrawing Stadium;
    FStadiumAudience Audience;
    FLockerDrawing Lockers;
    struct FRigPaint
    {
        double ScheduledTick = -1., DisplayTick = -1.;
        bool bVisible = false;
        float Time = -1.f, FellAt = 0.f;
        int Capacity = -1;
        bool Down = false, Ready = false, Remote = false;
    };
    FRigPaint Painted[8];
    FVector2D BallSockets[8] {};
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> RigTextures;
    UTexture2D* LoadArt(const TCHAR* Filename);
    UPROPERTY() TObjectPtr<UTexture2D> Court;
    bool PrepareChallengers(const struct FMatchView& View, FVector2D (&Positions)[8]);
    FBallDrawing MatchBall;
    FCourtEffects Effects;
    FStadiumLight Light;
    bool bDiagnostics = false;
    UPROPERTY() TObjectPtr<UTexture2D> Minimap;
    UPROPERTY() TObjectPtr<UTexture2D> Markings;
    void DrawLocalRoster(const Skirmball::FSportMatch& Match, const int (&LocalSlots)[8], const FVector2D (&Positions)[8], float Fraction);
};
