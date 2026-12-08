#pragma once

#include "CoreTypes.h"

#if !UE_BUILD_SHIPPING
#include "../Match/SportMatch.h"
class AMatchState;
struct FMatchFrame;
struct FSeatSample;

class FPracticeOpponent
{
public:
    FSeatSample Sample(const AMatchState* State, int Seat, uint32 Sequence);
private:
    Skirmball::FSeatCommand TeamCommand(const FMatchFrame& Frame, int Seat, Skirmball::FBall& Ball);
    Skirmball::FSeatCommand DelayedInput(const Skirmball::FSeatCommand& Command, int Seat);
    std::array<Skirmball::FSeatCommand, 14> ReactionQueue {};
    int ReactionIndex = 0;
    Skirmball::FTeamRoles Roles;
    Skirmball::FBotDecision Decision;
    Skirmball::FPoint LastBall, BallVelocity;
    uint32 LastTick = 0, LastGoal = 0;
    bool bStarted = false;
};
#endif
