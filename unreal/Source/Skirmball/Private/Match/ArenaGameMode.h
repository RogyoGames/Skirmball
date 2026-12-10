#pragma once

#include "GameFramework/GameModeBase.h"
#include "SportMatch.h"
#include "RefereeTiming.h"
#include "MatchRig.h"
#include "GoalLightingReview.h"
#include "RescueSequenceReview.h"
#include "GuardSequenceReview.h"
#include "PlacementSequenceReview.h"
#include "EquipmentSequenceReview.h"
#include "OrdnanceSequenceReview.h"
#include "ArenaGameMode.generated.h"

class AMatchController;
enum class ELocalMatchPhase : uint8 { Playing, Preparation, Paused, Finished };

UCLASS()
class AArenaGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AArenaGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
    virtual FString InitNewPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& Id,
        const FString& Options, const FString& Portal) override;
    virtual void StartPlay() override;
    ELocalMatchPhase LocalPhase() const { return Phase; }
    Skirmball::FMatchPreparation& Preparation() { return Setup; }
    int SelectedLocal = 0;
    int LocalCount() const;
    bool ObserveLocalPad(FPlatformUserId User, FInputDeviceId Device, bool StartPressed);
    bool HasMissingLocalPad() const;
    bool CouchSlotActive(int Slot) const;
    bool CouchSlotSimulated(int Slot) const;
    bool CanAddCouchSeat() const { return ActiveLocalMask() != 15; }
    bool CanSwitchCouchTeam(int Slot) const;
    bool CanApproachLocker() const;
    int CouchDriver() const;
    int LocalControlSeat(const AMatchController& Controller) const;
    FString CouchInputSource(int Slot) const;
    Skirmball::FPoint CouchDirection(int Slot) const;
    void SetCouchDirection(int Slot, Skirmball::FPoint Direction);
    void AddCouchSeat();
    void ToggleCouchSeat(int Slot);
    void SwitchCouchTeam(int Slot);
    void CycleCouchDriver();
    void GatherCouchSeats();
    void StopCouchSeats();
    void ApproachLocker();
    void LocalPadConnectionChanged(FInputDeviceId Device, bool Connected);
    void ChooseFormat(int Size);
    bool CanChangeLocalTeam() const;
    void ChangeLocalTeam();
    void ReturnToPreparation();
    void StartLocalRound(bool bWatch);
    void ToggleLocalPause();
    bool IsExhibition() const { return bExhibition; }
#if !UE_BUILD_SHIPPING && !UE_SERVER
    void CapturePresentationReviews(FVector2D Origin, float PixelsPerMetre)
    {
        GoalLighting.Capture(Match, Phase == ELocalMatchPhase::Finished);
        RescueReview.Capture(Match, Origin, PixelsPerMetre);
        GuardReview.Capture(Match, Origin, PixelsPerMetre);
        PlacementReview.Capture(Match, Origin, PixelsPerMetre, LocalPresentationFraction());
        EquipmentReview.Capture(Match, Origin, PixelsPerMetre);
        OrdnanceSequence.Capture(Match, Origin, PixelsPerMetre);
    }
#endif
    const Skirmball::FSportMatch& GetMatch() const { return Match; }
#if UE_SERVER && !UE_BUILD_SHIPPING
    FRefereeTiming* GetTimingProbe() { return bMeasureTicks ? &Timing : nullptr; }
#endif
    int WinningTeam() const { return Match.Result().Winner(); }
    float LocalPresentationFraction() const;
    bool SampleLocalChallenger(int Seat, Skirmball::FChallengerPose& Pose, float& MatchSeconds) const;
    virtual void Logout(AController* Exiting) override;
    virtual void Tick(float DeltaSeconds) override;
private:
    void AssignLocalSeats(bool NewRound = false);
    void ResetLocalRound();
    void RefreshLocalDevices();
    void RefreshControllerPause();
    uint8 ActiveLocalMask() const;
    int PrimaryCouchSlot() const;
    void RouteCouchCommands(std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands);
    int SelectedDriver = INDEX_NONE;
    std::array<Skirmball::FPoint, 4> CouchDirections {};
    uint8 GatherMask = 0;
    Skirmball::FSportMatch Match;
    Skirmball::FMatchRig Rig;
    Skirmball::FMatchPreparation Setup;
    ELocalMatchPhase Phase = ELocalMatchPhase::Playing;
    bool bExhibition = false;
    bool bPausedForController = false;
    double NextDeviceRefresh = 0;
    TWeakObjectPtr<AMatchController> Controllers[Skirmball::FSportMatch::MaxPlayers];
    double Accumulator = 0;
#if UE_SERVER && !UE_BUILD_SHIPPING
    bool bMeasureTicks = false;
    FRefereeTiming Timing;
#endif
#if !UE_BUILD_SHIPPING && !UE_SERVER
    bool bCircleReview = false;
    FGoalLightingReview GoalLighting;
    FRescueSequenceReview RescueReview;
    FGuardSequenceReview GuardReview;
    FPlacementSequenceReview PlacementReview;
    FEquipmentSequenceReview EquipmentReview;
    FOrdnanceSequenceReview OrdnanceSequence;
#endif
};
