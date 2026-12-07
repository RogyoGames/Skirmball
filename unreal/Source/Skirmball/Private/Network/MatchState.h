#pragma once

#include "GameFramework/GameStateBase.h"
#include "MatchState.generated.h"

namespace Skirmball { class FSportMatch; }

USTRUCT()
struct FChallengerGesture
{
    GENERATED_BODY()
    UPROPERTY() uint16 LastThrow = 0;
    UPROPERTY() uint16 LastShot = 0;
    UPROPERTY() uint8 Kind = 0;
    UPROPERTY() uint8 Power = 0;
    UPROPERTY() uint8 Direction = 0;
    UPROPERTY() uint8 Effects = 0;
};

USTRUCT()
struct FRobotAppearance
{
    GENERATED_BODY()
    UPROPERTY() uint8 Role = 0;
    UPROPERTY() uint8 Pose = 0;
    UPROPERTY() uint8 Direction = 0;
    UPROPERTY() uint16 StartTick = 0;
};

USTRUCT()
struct FMatchFrame
{
    GENERATED_BODY()

    UPROPERTY() uint32 Tick = 0;
    UPROPERTY() TArray<FIntPoint> Players;
    UPROPERTY() TArray<uint8> Status;
    UPROPERTY() TArray<int16> Heading;
    UPROPERTY() TArray<uint8> Pose;
    UPROPERTY() TArray<FIntPoint> Velocities;
    UPROPERTY() TArray<uint32> Receipts;
    UPROPERTY() TArray<uint8> Equipment;
    UPROPERTY() TArray<FChallengerGesture> Gestures;
    UPROPERTY() uint8 BallCharge = 0;
    UPROPERTY() uint8 ChargePower = 0;
    UPROPERTY() TArray<FIntPoint> Robots;
    UPROPERTY() TArray<FRobotAppearance> RobotViews;
    UPROPERTY() TArray<FIntPoint> Shots;
    UPROPERTY() FIntPoint Ball = FIntPoint::ZeroValue;
    UPROPERTY() int8 Carrier = -1;
    UPROPERTY() uint8 Home = 0;
    UPROPERTY() uint8 Away = 0;
};

UCLASS()
class AMatchState : public AGameStateBase
{
    GENERATED_BODY()

public:
    AMatchState();
    void Capture(const Skirmball::FSportMatch& Match);
    void SetReceipt(int Seat, uint32 Sequence);
    FVector2D SmoothedPlayer(int Seat) const;
    const FMatchFrame& GetFrame() const { return Frame; }
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION() void OnRep_Frame();
    UPROPERTY(ReplicatedUsing=OnRep_Frame) FMatchFrame Frame;
    FVector2D PreviousPositions[8] {};
    FVector2D LastConfirmed[8] {};
    double ReceivedAt = 0;
    double InterpolationSeconds = 1.0 / 60.0;
    uint32 PreviousTick = 0;
};
