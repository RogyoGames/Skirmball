#pragma once

#include "MatchFrame.h"
#include "../Match/ChallengerPose.h"

struct FPresentedMatchBall
{
    FBallViewSample State;
    FVector2D Ground;
    float Height, Degrees, Power;
};

struct FChallengerRecovery
{
    Skirmball::FPoint Offset;
    double StartTick = -1.;
    uint32 Goal = 0;
};

struct FMatchView
{
    const FMatchFrame& From;
    const FMatchFrame& To;
    double Tick;
    float Fraction;
    const TMap<uint32, int32>* NextRobots = nullptr;
    const TMap<uint32, int32>* NextShots = nullptr;

    // Only locomotion may continue briefly beyond the confirmed event and ball clock.
    double MotionTick = Tick;
    TConstArrayView<FChallengerRecovery> Recoveries;
    const FPresentedMatchBall Ball = SampleBall();
    Skirmball::FChallengerPose Player(int Seat) const;
    FVector2D BallPosition() const { return Ball.Ground; }
    float BallHeight() const { return Ball.Height; }
    float BallDegrees() const { return Ball.Degrees; }
    float ChargePower() const { return Ball.Power; }
    FVector2D RobotPosition(int Index) const;
    float RobotDegrees(int Index) const;
    FVector2D ShotPosition(int Index) const;
    float Age(uint16 EventTick) const;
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
    FMatchView PrepareDrawing(const FMatchFrame& AuthorityOrEmpty, const FMatchView& Display) const;

private:
    struct FEntry
    {
        FMatchFrame Frame;
        TMap<uint32, int32> Robots;
        TMap<uint32, int32> Shots;
    };
    static constexpr int Capacity = 32;
    TArray<FEntry> Entries;
    int First = 0;
    int Count = 0;
    double PlayTick = 0;
    double LocomotionTick = 0;
    double LastReceive = 0;
    double LastSample = 0;
    double PacketSpacing = 1;
    double LateMargin = 0;
    TArray<FChallengerRecovery, TInlineAllocator<8>> Recoveries;
    bool bPlaying = false;
    FMatchView ViewAt(const FMatchFrame& AuthorityOrEmpty, double ConfirmedTick, double DrawingTick) const;
    const FEntry& At(int Offset) const { return Entries[(First + Offset) % Capacity]; }
};
