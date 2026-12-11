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
    // Contact includes the world point and yaw on the wire. Earlier frames used it for ground pickups only.
    enum : uint8 { HandReception = 1u << 1, BallContact = 1u << 5 };
    bool HasBallContact() const { return (Effects & BallContact) != 0; }
    bool IsGroundPickup() const { return (Effects & (BallContact | HandReception)) == BallContact; }
    UPROPERTY() uint8 Shield = 0;
    UPROPERTY() uint8 Reflector = 0;
    UPROPERTY() uint8 Deflection = 0;
    UPROPERTY() FIntPoint Contact = FIntPoint::ZeroValue;
    UPROPERTY() int16 ContactYaw = 0;
    UPROPERTY() uint8 DashHeading = 0;
    enum : uint8 { NoAim, LockedAim, GroundAim, ManualAim };
    UPROPERTY() uint8 AimKind = NoAim;
    UPROPERTY() int32 Target = -1;
    UPROPERTY() FIntPoint AimPoint = FIntPoint::ZeroValue;
    UPROPERTY() int8 Receiver = -1;
    UPROPERTY() uint16 Loadout = 0xfff;
    UPROPERTY() uint8 LockerCredits = 0;
    UPROPERTY() int8 LockerStation = -1;
    UPROPERTY() uint16 KnockoutTick = 0;
    UPROPERTY() FIntPoint KnockoutAt = FIntPoint::ZeroValue;
    UPROPERTY() uint8 KnockoutHeading = 0;
    UPROPERTY() uint8 HealDose = 90;
    UPROPERTY() uint8 HealMount = 0;
    UPROPERTY() uint8 FieldReserve = 255;
    UPROPERTY()
    uint8 CentreJumpSteps = 0;
    UPROPERTY() uint8 Boundary = 0;
    UPROPERTY() FIntPoint RecoilStart = FIntPoint::ZeroValue;
    UPROPERTY() FIntPoint RecoilEnd = FIntPoint::ZeroValue;
    UPROPERTY() FIntPoint RecoilContact = FIntPoint::ZeroValue;
    UPROPERTY() uint16 RecoilTick = 0;
    UPROPERTY() uint16 TrailEndTick = 0;
};

USTRUCT()
struct FRobotAppearance
{
    GENERATED_BODY()
    UPROPERTY() uint8 Role = 0;
    UPROPERTY() uint8 Aim = 0;
    UPROPERTY() uint8 WeaponPose = 0;
    UPROPERTY() uint16 FieldTick = 0;
    UPROPERTY() uint16 Travel = 0;
    UPROPERTY() uint16 RightTrack = 0;
    UPROPERTY() uint8 RescuePhase = 0;
    UPROPERTY() uint8 Passenger = 0;
    static constexpr int ScanBearingBits = 12;
    static constexpr int ScanBearingUnits = 1 << ScanBearingBits;
    UPROPERTY() uint8 ScanStep = 0;
    UPROPERTY() uint16 ScanBearing = 0;
    UPROPERTY() FIntPoint ScanTarget = FIntPoint::ZeroValue;
    bool IsScanning() const;
    float ScanProgress(double RefereeTicksAfterSample) const;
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
    UPROPERTY() uint8 Fade = 255;
    UPROPERTY() FIntPoint Landing = FIntPoint::ZeroValue;
    UPROPERTY() uint16 LifeMs = 0;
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
    UPROPERTY() uint32 WreckId = 0;
    UPROPERTY() uint8 Cleaning = 0;
    UPROPERTY() FIntPoint WreckImpact = FIntPoint::ZeroValue;
    UPROPERTY() FIntPoint Origin = FIntPoint::ZeroValue;
    UPROPERTY() uint16 DurationMs = 0;
    UPROPERTY() int8 SurfaceTeam = -1;
    enum : uint8 { Impact, Blast, Warning, Wreck, CriticalImpact, Recovery, ArtilleryWarning, ArtilleryLanding, SurfaceContact };
    uint8 WreckModel() const { return Value & 7; }
    bool HasWreckAnimation() const { return Kind == Wreck && (Value & 8) == 0; }
    float WreckBearing() const { return Radius * (2.f * PI / 65536.f); }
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
    UPROPERTY() uint8 Flight = 0;
    UPROPERTY() uint8 Settling = 0;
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
    bool SamePhase(const FBallViewSample& Other) const
    {
        return Carrier == Other.Carrier && Flight == Other.Flight && Charge == Other.Charge && bWaiting == Other.bWaiting;
    }
};

USTRUCT()
struct FBallPhaseSample
{
    GENERATED_BODY()
    UPROPERTY() uint32 Tick = 0;
    UPROPERTY() FBallViewSample Ball;
};

USTRUCT()
struct FMatchPlayerResult
{
    GENERATED_BODY()
    UPROPERTY() uint32 Goals = 0;
    UPROPERTY() uint32 Assists = 0;
    UPROPERTY() uint32 Saves = 0;
    UPROPERTY() uint32 Steals = 0;
    UPROPERTY() uint32 OpponentsKnockedOut = 0;
    UPROPERTY() uint32 TimesKnockedOut = 0;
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
    UPROPERTY() int8 LeadingDefender = -1;
    UPROPERTY() int8 GoalFinisher = -1;
    UPROPERTY() int8 GoalAssistant = -1;
    UPROPERTY() int16 GoalY = 0;
    UPROPERTY() uint8 StockCycle = 0;
    UPROPERTY() uint16 StockChangedTick = 0;
    UPROPERTY() uint8 SoldHome = 0;
    UPROPERTY() uint8 SoldAway = 0;
    UPROPERTY() uint8 GateMask = 0;
    UPROPERTY() uint16 BallHeight = 0;
    UPROPERTY() uint8 BallFlight = 0;
    UPROPERTY() uint16 BallLaunchTick = 0;
    UPROPERTY() bool bWaitingForKickoff = false;
    UPROPERTY()
    bool bCentreJumpStripsOpen = false;
    UPROPERTY() uint16 RestartStepsLeft = 0;
    UPROPERTY() uint16 PriorityStepsLeft = 0;
    UPROPERTY() uint8 CampExitPhase = 0;
    UPROPERTY() FIntPoint CampExitAt = FIntPoint::ZeroValue;
    UPROPERTY() uint16 CampExitTick = 0;
    UPROPERTY() uint16 CampExitHeight = 0;
    UPROPERTY() int16 CampExitYaw = 0;
    UPROPERTY() uint8 CampExitFlight = 0;
    UPROPERTY() int8 RestartTeam = -1;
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
    UPROPERTY() bool bWonByGoalLimit = false;
    UPROPERTY() bool bGoldenGoal = false;
    UPROPERTY() bool bPractice = false;
    UPROPERTY() uint16 SecondsLeft = 300;
    UPROPERTY() uint32 FinishedAtTick = 0;
    UPROPERTY() TArray<FMatchPlayerResult> Results;
    static constexpr int PreviousBallTicks = 7;
    UPROPERTY() TArray<FBallViewSample> BallHistory;
    static constexpr int PhaseHistoryTicks = 31;
    UPROPERTY() TArray<FBallPhaseSample> BallPhaseSamples;
    bool ShowsResultAt(double DisplayTick) const;
    FBallViewSample CurrentBall() const;
    bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& Success);
private:
    bool SerializeState(FArchive& Ar);
#if WITH_DEV_AUTOMATION_TESTS
    friend class FSkirmballSnapshotReferenceTest;
    bool SerializeReferenceState(FArchive& Ar);
#endif
};

template<> struct TStructOpsTypeTraits<FMatchFrame> : TStructOpsTypeTraitsBase2<FMatchFrame>
{
    enum { WithNetSerializer = true, WithNetSharedSerialization = true };
};
