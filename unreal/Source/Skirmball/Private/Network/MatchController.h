#pragma once

#include "GameFramework/PlayerController.h"
#include "OwnerMovement.h"
#include "../Presentation/MatchDebugOverlay.h"
#include "../Match/ChallengerPose.h"
#include "PracticeOpponent.h"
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

class FOwnerCommandHistory
{
public:
    static constexpr int PacketCapacity = 16;
    static constexpr int PredictionCapacity = 64;
    FOwnerCommandHistory() { Commands.Reserve(PredictionCapacity); Packet.Reserve(PacketCapacity); }
    void Reset() { Commands.Reset(); Packet.Reset(); }
    const TArray<FSeatSample>& Record(const FSeatSample& Sample, uint32 Receipt);
    const TArray<FSeatSample>& ForPrediction() const { return Commands; }
private:
    TArray<FSeatSample> Commands;
    TArray<FSeatSample> Packet;
};

UCLASS()
class AMatchController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void ReceivedPlayer() override;
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void ToggleMenu();
    void ClearRoundInput();
    int SelectedFleetRow = 0;
    int SelectedAiGroup = 0;
    void ToggleHelp() { DebugOverlay.ToggleHelp(*this); }
    void TogglePerformance() { DebugOverlay.TogglePerformance(); }
#if !UE_SERVER && !UE_BUILD_SHIPPING
    float VisiblePerformancePeakMs() const { return DebugOverlay.VisiblePerformancePeakMs(); }
#endif
    bool ToggleCouchLab() { return DebugOverlay.ToggleCouchLab(*this); }
    bool CycleCouchDriver() { return DebugOverlay.CycleCouchDriver(*this); }
    void CloseHelp() { DebugOverlay.CloseHelp(*this); }
    void SyncLocalMenu();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void AssignSeat(int NewSeat) { Seat = NewSeat; }
    int GetSeat() const { return Seat; }
    FSeatSample Consume();
    void CaptureCorrection(uint32 Tick, const Skirmball::FChallenger& Body, bool HasBall, bool Finished);
    bool PredictLocalPose(Skirmball::FChallengerPose& Pose, float* MatchSeconds = nullptr) const;
    uint32 GetAcknowledged() const { return Acknowledged; }
    FVector2D LocalMovementStick() const { return CameraStick; }

private:
    UFUNCTION(Server, Unreliable) void ServerCommands(const TArray<FSeatSample>& Samples);
    UPROPERTY(Replicated) int8 Seat = -1;
    UPROPERTY(ReplicatedUsing=OnRep_Correction) FOwnerMovement Correction;
    UFUNCTION() void OnRep_Correction();
    uint32 Acknowledged = 0;
    FOwnerCommandHistory History;
    struct FPredictedStep
    {
        Skirmball::FChallengerPose Start, Half, End;
        uint32 Tick = 0;
        bool bHasPair = false;
        bool bValid = false;
    };
    mutable FPredictedStep PredictedStep;
    void RebuildPredictedStep() const;
    TArray<FSeatSample> Pending;
    FSeatSample Continuous;
    FVector2D CameraStick = FVector2D::ZeroVector;
    TSharedPtr<class SWidget> Menu;
    FMatchDebugOverlay DebugOverlay;
    int DisplayedLocalPhase = -1;
    bool bSeatProbeStarted = false;
#if !UE_BUILD_SHIPPING
    FPracticeOpponent PracticeOpponent;
    bool bDeploymentFireHeld = false;
#endif
    uint32 NextSequence = 1;
    double SendAccumulator = 0;
    double LastInputWallTime = 0;
    bool FocusWasDown = false;
    bool PendingFocusPress = false;
    uint8 Held = 0;
    uint8 Pressed = 0;
    uint8 Released = 0;
    uint32 QuietTicks = 0;
};
