#pragma once

#include "GameFramework/HUD.h"
#include "ChallengerDrawing.h"
#include "ChallengerPosePhases.h"
#include "ChallengerMarkers.h"
#include "AssistMarkers.h"
#include "FleetDrawing.h"
#include "DisplayProbe.h"
#include "MatchCamera.h"
#include "MatchSound.h"
#include "StadiumDrawing.h"
#include "BallDrawing.h"
#include "CourtEffects.h"
#include "CombatFieldDrawing.h"
#include "StadiumLight.h"
#include "StadiumAudience.h"
#include "LockerDrawing.h"
#include "RescueDrawing.h"
#include "ArenaHud.generated.h"

UCLASS()
class AArenaHud : public AHUD
{
    GENERATED_BODY()
public:
    const FFleetDrawing& FleetArt() const { return Fleet; }
    UTexture2D* CapacitySheet() const { return CapacityIcons.Get(); }
    bool IsSoundMuted() const { return Sound.IsMuted(); }
    bool IsCourtReady() const { return bCourtReady; }
    void ToggleSound() { Sound.Toggle(); }
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    FVector2D ScreenToCourt(FVector2D Pixel) const { return Camera.ScreenToCourt(Pixel); }
    static AArenaHud* SharedViewport(const APlayerController& Controller);
    static void AddReferencedObjects(UObject* Object, FReferenceCollector& Collector);
private:
    bool bCourtReady = false;
    bool OwnsSharedViewport() const;
    void InitializePresentation();
    TSharedPtr<FChallengerDrawing> Drawing;
    TSharedPtr<FChallengerDrawing> FieldDrawings[3];
    static constexpr float CapacityPixelsPerMeter = 48.f;
    UTexture2D* UpdateCapacity(int Seat, int Slot, const float (&Channels)[32]);
    void DrawCapacity(UTexture2D* Texture, FVector2D Center, float Scale);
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
    FString LockerReviewPath, OrdnanceReviewPath;
    int32 OrdnanceCaptureStage = 0;
    uint8 ReviewedFirstLanding[2] {};
    uint8 CapturedDeployments = 0;
    void CaptureOrdnance(const FMatchView& View);
    void CaptureDeployments(const FMatchView& View);
    int32 LockerCaptureStage = 0;
    void CaptureLocker(const FMatchFrame& Frame);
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
    void CaptureHealing(const FMatchFrame& Frame, FVector2D Center, float Diameter, int OwnerSeat);
    void CaptureMotion(uint32 Tick, FVector2D Corner, double Width, int Seat);
#endif
    FMatchCamera Camera;
    FMatchSound Sound;
    FChallengerMarkers Markers;
    FAssistMarkers Assists;
    FFleetDrawing Fleet;
    FRescueDrawing Rescue;
    FStadiumDrawing Stadium;
    FStadiumAudience Audience;
    FLockerDrawing Lockers;
    struct FRigPaint
    {
        FChallengerPosePhases ScheduledPhases;
        double ScheduledTick = -1., DisplayTick = -1.;
        bool bVisible = false;
        float Time = -1.f, FellAt = 0.f;
        FVector2D DashHeading = FVector2D::ZeroVector;
        float DashTravel = 0.f;
        float JumpHeight = 0.f;
        int Capacity = -1;
        bool Down = false, Carried = false, DeliveryScan = false, Settled = false;
        bool Ready = false, Remote = false;
    };
    FRigPaint Painted[8];
    Skirmball::FChallengerSockets PoseSockets[8];
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> RigTextures;
    UTexture2D* LoadArt(const TCHAR* Filename);
    UPROPERTY() TObjectPtr<UTexture2D> Court;
    bool PrepareChallengers(const struct FMatchView& View, FVector2D (&Positions)[8], uint8& DashMask);
    FBallDrawing MatchBall;
    FCourtEffects Effects;
    FCombatFieldDrawing CombatField;
    FStadiumLight Light;
    bool bDiagnostics = false;
    UPROPERTY() TObjectPtr<UTexture2D> Minimap;
    UPROPERTY() TObjectPtr<UTexture2D> CapacityIcons;
    struct FRosterSelection
    {
        int Seat = INDEX_NONE;
        int Equipment = INDEX_NONE;
        double LastMatchTick = -1.;
        double SwitchedAt = -1.;
    };
    FRosterSelection RosterSelections[4];
    UPROPERTY() TObjectPtr<UTexture2D> Markings;
    void DrawRoster(const FMatchView& View, const int (&LocalSlots)[8], const FVector2D (&Positions)[8], FVector2D BallAt);
    void DrawRosterCard(const FMatchView& View, int Seat, int LocalSlot, FVector2D At, FVector2D Size, float Scale);
};
