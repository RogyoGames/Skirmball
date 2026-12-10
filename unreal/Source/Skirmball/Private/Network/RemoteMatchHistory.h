#pragma once

#include "MatchFrame.h"
#include "RemoteShotMotion.h"
#include "../Match/ChallengerPose.h"

struct FPresentedMatchBall
{
    FBallViewSample State;
    FVector2D Ground;
    float Height, Degrees, Power;
};

struct FPresentedProjectile
{
    FVector2D Ground;
    float Age;
    float Opacity;
};

struct FChallengerRecovery
{
    Skirmball::FPoint Offset;
    double StartSeconds = -1.;
    double DurationSeconds = 0.;
    uint32 Goal = 0;
    uint16 KnockoutTick = 0;
};

struct FMatchView
{
    const FMatchFrame& From;
    const FMatchFrame& To;
    double Tick;
    float Fraction;
    const TMap<uint32, int32>* NextRobots = nullptr;
    const TMap<uint32, int32>* NextShots = nullptr;

    // A bounded presentation lead never advances event, damage or ball ownership.
    double MotionTick = Tick;
    TConstArrayView<FChallengerRecovery> Recoveries;
    double GaitHorizonTicks = 6.;
    double PresentationSeconds = 0.;
    const FPresentedMatchBall Ball = SampleBall();
    TConstArrayView<FVector2D> FromRobotCoast, ToRobotCoast;
    TConstArrayView<Skirmball::RemoteShotMotion::FTravel> ToShotTravel;
    uint32 NewestReceivedTick = To.Tick;
    double RefillRate = 1.;
    Skirmball::FChallengerPose Player(int Seat) const;
    const FChallengerGesture& PlayerGesture(int Seat) const;
    const FChallengerGesture& HandlingGesture(int Seat) const;
    FVector2D BallPosition() const { return Ball.Ground; }
    float BallHeight() const { return Ball.Height; }
    float BallDegrees() const { return Ball.Degrees; }
    float ChargePower() const { return Ball.Power; }
    const FRobotAppearance& NextRobot(int Index) const;
    FVector2D RobotPosition(int Index) const;
    float RobotDegrees(int Index) const;
    FPresentedProjectile Projectile(int Index) const;
    FVector2D ShotPosition(int Index) const { return Projectile(Index).Ground; }
    float Age(uint16 EventTick) const;
    double ConfirmedTickForDrawing(double FutureMotionTick) const;
    double NextDrawingDeadline(double After, double Step, bool bRefineRefill) const;
    double LastPreparedMotionTick(bool bUseConfirmedSpan = true) const;
private:
    FPresentedMatchBall SampleBall() const;
};

// Client-only storage is allocated on receipt. Authority samples its current frame directly.
class FRemoteMatchHistory
{
public:
    void Receive(const FMatchFrame& Frame, double Now);
    FMatchView Sample(const FMatchFrame& AuthorityOrEmpty, double Now);
    FMatchView DrawingAt(const FMatchFrame& AuthorityOrEmpty, const FMatchView& Display, double MotionTick) const;

private:
    struct FEntry
    {
        FMatchFrame Frame;
        TMap<uint32, int32> Robots;
        TMap<uint32, int32> Shots;
        TArray<FVector2D> RobotCoast;
        TArray<Skirmball::RemoteShotMotion::FTravel> ShotTravel;
    };
    static constexpr int Capacity = 32;
    TArray<FEntry> Entries;
    int First = 0;
    int Count = 0;
    double PlayTick = 0;
    double LocomotionTick = 0;
    double LastReceive = 0;
    double LastSample = 0;
    double ConfirmedRate = 1.;
    double RefillRate = 1.;
    double PacketSpacing = 1;
    double LateMargin = 0;
    TArray<FChallengerRecovery, TInlineAllocator<8>> Recoveries;
    bool bPlaying = false;
    double PlayoutReserveTicks() const;
    double GaitHorizonTicks() const;
    FMatchView ViewAt(const FMatchFrame& AuthorityOrEmpty, double ConfirmedTick, double DrawingTick) const;
    const FEntry& At(int Offset) const { return Entries[(First + Offset) % Capacity]; }
};
