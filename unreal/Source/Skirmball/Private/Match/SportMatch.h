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
    float WeaponAge = 10.f;
    float GestureAge = 2.f;
    FLoadout Kit;
    bool bInLocker = false;
    float RoomDelay = 0;
    FPersonalCapacity Personal;
    int Receiver = -1;
    int Lock = -1;
    bool bAimFlick = false;
    bool bGather = false;
    FPoint Contact;
    float ContactYaw = 0;
    FPoint Impulse;
    float ImpulseSeconds = 0;
    int PreviousSelector = 0;
    uint32_t GestureTick = 0;
    uint32_t WeaponTick = 0;
    uint8_t Gesture = 0;
    float GesturePower = 0;
    bool bThroughHeld = false, bFireHeld = false;
    uint8_t Focus = 0;
    FPoint ThrowDirection;
    int Health = 6;
    bool bTransported = false;
    float StationSeconds = 0;
    FPoint BallCarryPosition() const { return Position + Facing * .31f - FPoint{Facing.Y, -Facing.X} * .28f; }
    bool IsDown() const { return !Health || bTransported; }
    void Place(FPoint At);
    int Team = 0;
};

struct FBall
{
    FPoint Position;
    FPoint Velocity;
    float FlightSeconds = 0;
    float FlightDuration = 0;
    float OrientationRadians = 17.f * 3.14159265359f / 180.f;
    float SpinRadiansPerSecond = 0.f;
    float FlightAge = 1.f;
    uint32_t LaunchTick = 0;
    float Peak = 0;
    float Height = 0;
    uint8_t FlightKind = 0;
    float ChargeSeconds = 0;
    int Carrier = -1;
    int Thrower = -1;
    uint8_t Charge = 0;
    float HeldSeconds = 0, ReleaseDelay = 0;
    FPoint Windup, Travel;
    bool bBufferPass = false, bRequireRelease = false;
};

struct FTeamRoles { float NextReview = 0; int Presser = -1, Keeper = -1; };
struct FBotDecision { float Deadline = 0; uint8_t Choice = 0, PreviousHeld = 0; FPoint ShotTarget; };

struct FTeamTacticsView
{
    const FChallenger* Players;
    int HomeSize, PlayerCount;
    const FBall& MatchBall;
    float SimulationSeconds;
    int TeamStart(int Team) const { return Team ? HomeSize : 0; }
    int TeamCount(int Team) const { return Team ? PlayerCount - HomeSize : HomeSize; }
    int SelectReceiver(int Carrier, int Current, int Direction) const;
    void ReviewRoles(int Team, EAiLevel Level, FTeamRoles& Role, float StepSeconds) const;
    FSeatCommand ChooseCommand(int Seat, EAiLevel Level, const FTeamRoles& Role, FBotDecision& Decision,
                               ECapacity Kit, const FPoint* Threat) const;
};

struct FChallengerBotView
{
    int Seat;
    int Team;
    int CarrierTeam;
    FPoint Position;
    FPoint Facing;
    const FBall& Ball;

    FSeatCommand ChooseCommand(EAiLevel Level) const;
};

struct FSportEmitter
{
    FPoint Position, Order, Heading {0,1};
    FPoint PreviousPosition;
    float Age = 0, Cooldown = 0;
    int Owner = -1;
    bool bMobile = false, bOffensive = false;
};

struct FProjectile
{
    FPoint Position;
    FPoint Velocity;
    int Team = 0;
    float SecondsLeft = 0;
    int Damage = 1;
    uint32_t Id = 0, Born = 0;
    uint8_t Style = 0;
    float Radius = .19f;
    FPoint PreviousPosition;
    float BornSeconds = 0.f;
};

struct FCourtEffect
{
    FPoint Position;
    float Radius;
    uint32_t Tick;
    uint8_t Kind, Value;
    float BornSeconds;
};

struct FWarning
{
    FPoint Center;
    float Radius = 0;
    float Delay = 0;
    int Team = -1;
    int Damage = 0;
    float Duration = 0;
};

class FSportMatch
{
public:
    static constexpr int MaxPlayers = 8;
    static constexpr int MaxShots = 512;
    static constexpr float StepSeconds = 1.f / 60.f;
    static constexpr float RuleSeconds = 1.f / 120.f;
    explicit FSportMatch(int TeamSize = 2);
    FSportMatch(int Home, int Away);
    int TeamCount(int Team) const { return Team == 0 ? HomeSize : PlayerCount - HomeSize; }
    int TeamStart(int Team) const { return Team == 0 ? 0 : HomeSize; }
    static void AdvanceMovement(FChallenger& Player, const FSeatCommand& Command, bool Carrying = false, const FChallenger* Roster = nullptr, int Count = 0);
    void StepLocal(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats);
    float LocalSeconds() const { return LocalSteps * RuleSeconds; }
    void Step(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats);
    const FChallenger& Player(int Index) const { return Players[Index]; }
    void WriteChallengerDrawing(int Seat, const FChallengerPose& Pose, float Time, float (&Channels)[32]) const;
    float ElapsedSeconds() const { return SimulationSeconds; }
    FBall SampleLocalBall(float Fraction) const;
    const FBall& Ball() const { return MatchBall; }
    const FProjectile& Projectile(int Index) const { return Shots[Index]; }
    int NumShots() const { return ShotCount; }
    const FStadiumFleet& Fleet() const { return Robots; }
    void EnableFleet(bool Enabled) { bFleetEnabled = Enabled; }
    void Reinforce(bool Enabled) { Robots.SetReinforced(Enabled); }
    void ApplyPreparation(const FMatchPreparation& Setup);
    void PreparePressure();
    void Fire(FPoint Start, FPoint Velocity, int Team, int Damage, float Life, int Style = 0, float Radius = .19f);
    const FSportEmitter& Emitter(int Index) const { return Emitters[Index]; }
    int NumEmitters() const { return EmitterCount; }
    int NumEffects() const { return EffectCount; }
    const FCourtEffect& Effect(int Index) const { return Effects[Index]; }
    int NumWarnings() const { return WarningCount; }
    const FWarning& Warning(int Index) const { return Warnings[Index]; }
    void Warn(FPoint At, float Radius, float Delay, int Team, int Damage);
    void PushPlayer(int Seat,FPoint Offset);
    void RideAmbulance(int Seat, FPoint Position, float Progress);
    void Transport(int Seat, FPoint Position, bool bArrived);
    int NumPlayers() const { return PlayerCount; }
    int Scorer() const { return LastScorer; }
    const FLockerRoom& Room(int Team) const { return Rooms[Team]; }
    uint32_t GoalTick() const { return LastGoal; }
    float GoalAge() const { return SimulationSeconds - LastGoalTime; }
    bool WaitingForKickoff() const { return RestartRemaining > 0.f; }
    bool DoorOpen(int Index) const;
    float GoalHeightOnCourt() const { return ImpactY; }
    int Score(int Team) const { return Scores[Team]; }
    void SetEndlessPractice(bool Enabled) { bEndlessPractice = Enabled; }
    bool IsFinished() const { return !bEndlessPractice && (Scores[0] >= 3 || Scores[1] >= 3); }
    uint32_t Tick() const { return TickNumber; }
private:
    void Kickoff();
    FSeatCommand BotCommand(int Index);
    void ReviewRoles(int Team);
    int ClosestEnemy(int Team,FPoint Position,float Range,FPoint& Point) const;
    FTeamTacticsView TacticsView() const { return {Players.data(), HomeSize, PlayerCount, MatchBall, SimulationSeconds}; }
    FTeamRoles Roles[2];
    FBotDecision Decisions[MaxPlayers];
    float SimulationSeconds = 0;
    void AdvanceRules(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats);
    static void AdvanceMovementHalf(FChallenger& Player, const FSeatCommand& Command, bool Carrying, const FChallenger* Roster, int Count);
    void MovePlayer(int Index, const FSeatCommand& Command);
    void AdvanceBall(const std::array<FSeatCommand, MaxPlayers>& Input);
    void ReleaseBall(int Carrier, uint8_t Kind);
    void LaunchBall(int Carrier);
    void TakeBall(int Seat, const FSeatCommand& Input, bool Ground);
    int SelectReceiver(int Carrier, int Current, int Direction) const;
    void ResolveContacts();
    void AimAtOpponent(int Seat, FSeatCommand& Command);
    void AddEffect(FPoint Position, float Radius, int Kind, int Value);
    void Blast(FPoint Position, float Radius, int Team);
    void AdvanceShots();
    void UseEmitter(int Seat, const FSeatCommand& Input, bool FireEdge);
    void AdvanceEmitters();
    std::array<FSportEmitter, MaxPlayers * 2> Emitters {};
    int EmitterCount = 0;
    void DamagePlayer(int Seat, int Damage);
    void AdvanceWarnings();
    bool VisitLocker(int Seat, const FSeatCommand& Command);
    std::array<EAiLevel, 2> TeamLevels {EAiLevel::Medium, EAiLevel::Medium};
    FStadiumFleet Robots;
    bool bEndlessPractice = false;
    bool bFleetEnabled = true;
    std::array<FLockerRoom, 2> Rooms;
    std::array<FWarning, 64> Warnings {};
    int WarningCount = 0;
    std::array<FChallenger, MaxPlayers> Players {};
    std::array<FProjectile, MaxShots> Shots {};
    FBall MatchBall;
    FBall PreviousBall;
    bool bBallWasWaiting = false;
    int Scores[2] {};
    int LastScorer = -1;
    uint32_t LastGoal = 0;
    float ImpactY = 0;
    float LastGoalTime = -100.f, RestartRemaining = 0.f;
    float LockerDoorUntil[2] {};
    int OfferRevision = 0;
    int HomeSize;
    int PlayerCount;
    uint32_t NextShotId = 1;
    std::array<FCourtEffect, 512> Effects {};
    int EffectCount = 0;
    int ShotCount = 0;
    uint32_t TickNumber = 0;
    uint32_t LocalSteps = 0;
};
}
