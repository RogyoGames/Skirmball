#pragma once

#include "ArenaGeometry.h"
#include "ChallengerPose.h"
#include "StadiumFleet.h"
#include "PersonalCapacity.h"
#include <array>
#include <cstdint>

namespace Skirmball
{
enum EAction : uint8_t { Pass = 1, Through = 2, Shot = 4, Dash = 8, Fire = 16, Clear = 32, CycleLeft = 64, CycleRight = 128 };

struct FSeatCommand
{
    FPoint Move;
    FPoint Aim;
    uint8_t Held = 0;
    uint8_t Pressed = 0;
    uint8_t Released = 0;
    int8_t Receiver = 0;
    uint8_t Focus = 0;
    bool FocusPressed = false;
};

struct FChallenger
{
    FPoint Position;
    FPoint Previous;
    FPoint Facing {1, 0};
    FPoint Sight {1, 0};
    FPoint LastMove;
    FChallengerPose StartPose, HalfPose;
    bool bHasPosePair = false;
    int Cover = -1;
    float CoverStation = 0, CoverSide = 0, Exposure = 0;
    int CoverExit = 0;
    bool bPeeking = false, bGuard = false;
    FPoint Velocity;
    FPoint DashDirection;
    float DashSeconds = 0;
    float DashTravel = 0;
    float DashWindow = 0;
    uint8_t DashContacts = 0;
    uint8_t DashChain = 0;
    bool bAdvancedByDash = false;
    float DashCooldown = 0;
    float ShotCooldown = 0;
    FLoadout Kit;
    bool bInLocker = false;
    float RoomDelay = 0;
    FPersonalCapacity Personal;
    int Receiver = -1;
    int PreviousSelector = 0;
    uint32_t GestureTick = 0;
    uint32_t WeaponTick = 0;
    uint8_t Gesture = 0;
    uint8_t GesturePower = 0;
    uint8_t Focus = 0;
    FPoint ThrowDirection {1,0};
    int Health = 6;
    int Team = 0;
};

struct FBall
{
    FPoint Position;
    FPoint Velocity;
    float FlightSeconds = 0;
    float FlightDuration = 0;
    float FlightAge = 1.f;
    float Peak = 0;
    float Height = 0;
    uint8_t FlightKind = 0;
    float ChargeSeconds = 0;
    int Carrier = -1;
    int Thrower = -1;
    uint8_t Charge = 0;
};

struct FProjectile
{
    FPoint Position;
    FPoint Velocity;
    int Team = 0;
    float SecondsLeft = 0;
    int Damage = 1;
};

struct FWarning
{
    FPoint Center;
    float Radius = 0;
    float Delay = 0;
    int Team = -1;
    int Damage = 0;
};

class FSportMatch
{
public:
    static constexpr int MaxPlayers = 8;
    static constexpr int MaxShots = 512;
    static constexpr float StepSeconds = 1.f / 60.f;
    explicit FSportMatch(int TeamSize = 2);
    FSportMatch(int Home, int Away);
    int TeamCount(int Team) const { return Team == 0 ? HomeSize : PlayerCount - HomeSize; }
    int TeamStart(int Team) const { return Team == 0 ? 0 : HomeSize; }
    static void AdvanceMovement(FChallenger& Player, const FSeatCommand& Command, bool Carrying = false, const FChallenger* Roster = nullptr, int Count = 0);
    void Step(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats);
    const FChallenger& Player(int Index) const { return Players[Index]; }
    const FBall& Ball() const { return MatchBall; }
    const FProjectile& Projectile(int Index) const { return Shots[Index]; }
    int NumShots() const { return ShotCount; }
    const FStadiumFleet& Fleet() const { return Robots; }
    void EnableFleet(bool Enabled) { bFleetEnabled = Enabled; }
    void Reinforce(bool Enabled) { Robots.SetReinforced(Enabled); }
    void ApplyPreparation(const FMatchPreparation& Setup);
    void PreparePressure();
    void Fire(FPoint Start, FPoint Velocity, int Team, int Damage, float Life);
    void Warn(FPoint At, float Radius, float Delay, int Team, int Damage);
    void Transport(int Seat, FPoint Position, bool bArrived);
    int NumPlayers() const { return PlayerCount; }
    int Scorer() const { return LastScorer; }
    const FLockerRoom& Room(int Team) const { return Rooms[Team]; }
    uint32_t GoalTick() const { return LastGoal; }
    float GoalHeightOnCourt() const { return ImpactY; }
    int Score(int Team) const { return Scores[Team]; }
    bool IsFinished() const { return Scores[0] == 3 || Scores[1] == 3; }
    uint32_t Tick() const { return TickNumber; }
private:
    void Kickoff();
    FSeatCommand BotCommand(int Index) const;
    void MovePlayer(int Index, const FSeatCommand& Command);
    void AdvanceBall(const std::array<FSeatCommand, MaxPlayers>& Input);
    void ReleaseBall(int Carrier, uint8_t Kind);
    void AdvanceShots();
    void DamagePlayer(int Seat, int Damage);
    void AdvanceWarnings();
    bool VisitLocker(int Seat, const FSeatCommand& Command);
    std::array<EAiLevel, 2> TeamLevels {EAiLevel::Medium, EAiLevel::Medium};
    FStadiumFleet Robots;
    bool bFleetEnabled = true;
    std::array<FLockerRoom, 2> Rooms;
    std::array<FWarning, 64> Warnings {};
    int WarningCount = 0;
    std::array<FChallenger, MaxPlayers> Players {};
    std::array<FProjectile, MaxShots> Shots {};
    FBall MatchBall;
    int Scores[2] {};
    int LastScorer = -1;
    uint32_t LastGoal = 0;
    float ImpactY = 0;
    int HomeSize;
    int PlayerCount;
    int ShotCount = 0;
    uint32_t TickNumber = 0;
};
}
