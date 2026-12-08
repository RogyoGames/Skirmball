#pragma once

#include "CoreMinimal.h"
#include "MatchFrame.generated.h"


USTRUCT()
struct FChallengerGesture
{
    GENERATED_BODY()
    UPROPERTY() int8 MoveX = 0;
    UPROPERTY() int8 MoveY = 0;
    UPROPERTY() int16 Sight = 0;
    UPROPERTY() uint8 DashAge = 0;
    UPROPERTY() uint16 LastThrow = 0;
    UPROPERTY() uint16 LastShot = 0;
    UPROPERTY() uint8 Kind = 0;
    UPROPERTY() uint8 Power = 0;
    UPROPERTY() uint8 Direction = 0;
    UPROPERTY() uint8 Effects = 0;
    UPROPERTY() uint8 Shield = 0;
    UPROPERTY() uint8 Reflector = 0;
    UPROPERTY() uint8 Deflection = 0;
    UPROPERTY() FIntPoint Contact = FIntPoint::ZeroValue;
    UPROPERTY() int16 ContactYaw = 0;
    UPROPERTY() uint8 DashHeading = 0;
    UPROPERTY() int8 Target = -1;
    UPROPERTY() int8 Receiver = -1;
};

USTRUCT()
struct FRobotAppearance
{
    GENERATED_BODY()
    UPROPERTY() uint8 Role = 0;
    UPROPERTY() uint8 Pose = 0;
    UPROPERTY() uint8 Direction = 0;
    UPROPERTY() uint16 StartTick = 0;
    UPROPERTY() uint16 ActionTick = 0;
    UPROPERTY() uint32 Id = 0;
};

USTRUCT()
struct FShotAppearance
{
    GENERATED_BODY()
    UPROPERTY() uint32 Id = 0;
    UPROPERTY() uint16 Born = 0;
    UPROPERTY() uint8 Style = 0;
    UPROPERTY() int8 Team = 0;
    UPROPERTY() uint8 Direction = 0;
    UPROPERTY() uint8 Radius = 0;
};

USTRUCT()
struct FCourtCue
{
    GENERATED_BODY()
    UPROPERTY() FIntPoint At = FIntPoint::ZeroValue;
    UPROPERTY() uint16 Born = 0;
    UPROPERTY() uint16 Radius = 0;
    UPROPERTY() uint8 Value = 0;
    UPROPERTY() uint8 Kind = 0;
    enum : uint8 { Impact, Blast, Warning, Wreck };
};

USTRUCT()
struct FEmitterView
{
    GENERATED_BODY()
    UPROPERTY() FIntPoint At = FIntPoint::ZeroValue;
    UPROPERTY() uint16 Born = 0;
    UPROPERTY() uint8 Owner = 0;
    UPROPERTY() uint8 Flags = 0;
    UPROPERTY() uint8 Direction = 0;
    UPROPERTY() uint8 Cooldown = 0;
};

USTRUCT()
struct FBallViewSample
{
    GENERATED_BODY()
    UPROPERTY() FIntPoint At = FIntPoint::ZeroValue;
    UPROPERTY() int16 Bearing = 1700;
    UPROPERTY() int16 Rotation = 1700;
    UPROPERTY() uint16 Height = 0;
    UPROPERTY() int8 Carrier = -1;
    UPROPERTY() uint8 Flight = 0;
    UPROPERTY() uint8 Charge = 0;
    UPROPERTY() uint8 Power = 0;
    UPROPERTY() bool bWaiting = false;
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
    UPROPERTY() uint32 LastGoal = 0;
    UPROPERTY() int8 LastScorer = -1;
    UPROPERTY() int16 GoalY = 0;
    UPROPERTY() uint8 SoldHome = 0;
    UPROPERTY() uint8 SoldAway = 0;
    UPROPERTY() uint8 GateMask = 0;
    UPROPERTY() uint16 BallHeight = 0;
    UPROPERTY() uint8 BallFlight = 0;
    UPROPERTY() uint16 BallLaunchTick = 0;
    UPROPERTY() bool bWaitingForKickoff = false;
    UPROPERTY() int16 BallBearing = 1700;
    UPROPERTY() int16 BallRotation = 1700;
    UPROPERTY() uint8 BallCharge = 0;
    UPROPERTY() uint8 ChargePower = 0;
    UPROPERTY() TArray<FIntPoint> Robots;
    UPROPERTY() TArray<FRobotAppearance> RobotViews;
    UPROPERTY() TArray<FIntPoint> Shots;
    UPROPERTY() TArray<FShotAppearance> ShotViews;
    UPROPERTY() TArray<FCourtCue> Cues;
    UPROPERTY() TArray<FEmitterView> Emitters;
    UPROPERTY() FIntPoint Ball = FIntPoint::ZeroValue;
    UPROPERTY() int8 Carrier = -1;
    UPROPERTY() uint8 HomeSize = 2;
    UPROPERTY() uint32 Home = 0;
    UPROPERTY() uint32 Away = 0;
    UPROPERTY() bool bFinished = false;
    static constexpr int PreviousBallTicks = 7;
    UPROPERTY() TArray<FBallViewSample> BallHistory;
    FBallViewSample CurrentBall() const;
    bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& Success);
};

template<> struct TStructOpsTypeTraits<FMatchFrame> : TStructOpsTypeTraitsBase2<FMatchFrame>
{
    enum { WithNetSerializer = true, WithNetSharedSerialization = true };
};
