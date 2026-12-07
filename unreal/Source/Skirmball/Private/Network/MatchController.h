#pragma once

#include "GameFramework/PlayerController.h"
#include "OwnerMovement.h"
#include "../Presentation/MatchDebugOverlay.h"
#include "../Match/ChallengerPose.h"
#include "MatchController.generated.h"

USTRUCT()
struct FSeatSample
{
    GENERATED_BODY()
    UPROPERTY() uint32 Sequence = 0;
    UPROPERTY() int8 X = 0;
    UPROPERTY() int8 Y = 0;
    UPROPERTY() int8 AimX = 0;
    UPROPERTY() int8 AimY = 0;
    UPROPERTY() int8 Receiver = 0;
    UPROPERTY() uint8 Focus = 0;
    UPROPERTY() bool FocusPressed = false;
    UPROPERTY() uint8 Held = 0;
    UPROPERTY() uint8 Pressed = 0;
    UPROPERTY() uint8 Released = 0;
};

UCLASS()
class AMatchController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void ToggleMenu();
    void ClearRoundInput();
    int SelectedFleetRow = 0;
    int SelectedAiGroup = 0;
    void ToggleDebug(bool bPerformance) { DebugOverlay.Toggle(*this,bPerformance); }
    void CloseHelp() { DebugOverlay.CloseHelp(*this); }
    void SyncLocalMenu();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void AssignSeat(int NewSeat) { Seat = NewSeat; }
    int GetSeat() const { return Seat; }
    FSeatSample Consume();
    void CaptureCorrection(uint32 Tick, const Skirmball::FChallenger& Body, bool HasBall, bool Finished);
    bool PredictLocalPose(Skirmball::FChallengerPose& Pose, float* MatchSeconds = nullptr) const;
    uint32 GetAcknowledged() const { return Acknowledged; }

private:
    UFUNCTION(Server, Unreliable) void ServerCommands(const TArray<FSeatSample>& Samples);
    UPROPERTY(Replicated) int8 Seat = -1;
    UPROPERTY(ReplicatedUsing=OnRep_Correction) FOwnerMovement Correction;
    UFUNCTION() void OnRep_Correction();
    uint32 Acknowledged = 0;
    TArray<FSeatSample> History;
    TArray<FSeatSample> Pending;
    FSeatSample Continuous;
    TSharedPtr<class SWidget> Menu;
    FMatchDebugOverlay DebugOverlay;
    bool bReservedShotKey = false;
    int DisplayedLocalPhase = -1;
    bool bSeatProbeStarted = false;
    uint32 NextSequence = 1;
    double SendAccumulator = 0;
    bool FocusWasDown = false;
    bool PendingFocusPress = false;
    uint8 Held = 0;
    uint8 Pressed = 0;
    uint8 Released = 0;
    uint32 QuietTicks = 0;
};
