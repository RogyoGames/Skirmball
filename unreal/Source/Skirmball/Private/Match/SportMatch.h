#pragma once

#include "ArenaGeometry.h"
#include "MatchScoreboard.h"
#include "ChallengerMatchStats.h"
#include "ChallengerPose.h"
#include "StadiumFleet.h"
#include "PersonalCapacity.h"
#include <array>
#include <vector>
#include "MatchRandom.h"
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

enum class ECourtBoundary : uint8_t { Centre, GoalArea, CampLine };

struct FBoundaryRecoil
{
    static constexpr float TrailSeconds = .14f;
    FPoint Axis, Contact, Start, End;
    float Remaining = 0.f, Scale = 0.f;
    float StartSeconds = -100.f, TrailUntil = -100.f;
    ECourtBoundary Boundary = ECourtBoundary::Centre;
};

struct FCentreJump
{
    static constexpr uint8_t Duration = 48;
    int16_t ExitCentimetres = 0;
    uint8_t StepsLeft = 0;

    static float Height(float RemainingSteps)
    {
        const float Phase = std::clamp(RemainingSteps / Duration, 0.f, 1.f);
        return 6.f * Phase * (1.f - Phase);
    }
};

struct FChallenger
{
    static constexpr float RunningSpeed = 6.1f;
    static constexpr float CounterDashSpeedLimit = 38.f;
    static constexpr float ReflectorRadius = 1.215f;
    FBoundaryRecoil Recoil;
    FCentreJump CentreJump;
    void Repel(FPoint ContactPoint, FPoint Outward, float Now, ECourtBoundary Boundary);
    void Knock(FPoint Axis, float Speed);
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
    float DashSpeed = 17.8f;
    float DashTravel = 0;
    float DashWindow = 0;
    uint8_t DashContacts = 0;
    uint8_t DashChain = 0;
    bool bAdvancedByDash = false;
    float DashCooldown = 0;
    float WeaponAge = 10.f;
    ECapacity LastDischarge = ECapacity::Rifle;
    float GestureAge = 2.f;
    FLoadout Kit;
    bool bInLocker = false;
    bool bShopActionHeld = false;
    void CrossLockerThreshold(bool Inside);
    FPersonalCapacity Personal;
    int Receiver = -1;
    int Lock = -1;
    bool bAimFlick = false;
    bool bGroundAim = false, bWeaponCursor = false, bManualCursor = false, bCursorHeld = false, bCursorReady = false;
    ECapacity AimTool = ECapacity::Rifle;
    FPoint GroundPoint, WeaponCursor;
    int DroneMode = 0;
    float SwitchCooldown = 0.f;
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
    FChallengerMatchStats Stats;
    int Health = FPersonalCapacity::MaximumHealth;
    bool bTransported = false;
    FPoint FallDirection, KnockoutPosition, KnockoutFacing;
    uint32_t KnockoutTick = 0;
    float DownAge = 0.f;
    float LastRecoveryTime = -1.f;
    FPoint LastRecoveryStation;
    uint32_t RecoveryTick = 0;
    float RescueTransfer = 0.f;
    FChallengerSockets Sockets;
    FPoint BallCarryPosition(float Seconds) const;
    FPoint DeploymentHand(float Seconds) const;
    bool HasOutlet(float Seconds) const;
    bool IsDown() const { return !Health || bTransported; }
    void Place(FPoint At);
    int Team = 0;
};

struct FBall
{
    static constexpr float FullChargeSeconds = .65f;
    // Flight-only value distinct from every player throw command.
    static constexpr uint8_t Ejection = 5;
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
    int Passer = -1, Assistant = -1;
    int PickupTeam = -1;
    float PrioritySeconds = 0.f;
    uint8_t Charge = 0;
    float HeldSeconds = 0, ReleaseDelay = 0;
    FPoint Windup, Travel, FlightStart, FlightEnd;
    bool bBufferPass = false, bRequireRelease = false;
};

struct FCampBallExit
{
    FPoint Position;
    float Height = 0.f, Yaw = 0.f, Time = -100.f;
    uint32_t Tick = 0;
    uint8_t FlightKind = 0;
};

struct FTeamRoles { float NextReview = 0; int Presser = -1, Keeper = -1; };
struct FBotDecision { float Deadline = 0; uint8_t Choice = 0, PreviousHeld = 0; FPoint ShotTarget; };

struct FTeamTacticsView
{
    const FChallenger* Players;
    int HomeSize, PlayerCount;
    const FBall& MatchBall;
    float SimulationSeconds;
    bool Delivering = false;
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
    FPoint Launch, Landing;
    float Age = 0, Cooldown = 0, Flight = 0, PreviousFlight = 0, FlightSeconds = 0, DeployAge = 0;
    int Owner = -1;
    bool bMobile = false, bOffensive = false, bReleased = false, bRecalling = false;
    bool IsDeployed() const { return bReleased && Flight >= 1.f; }
};

struct FProjectile
{
    FPoint Position;
    FPoint Velocity;
    int Team = 0;
    float Life = 0;
    uint32_t Id = 0, Born = 0;
    uint8_t Style = 0;
    float Radius = .19f;
    FPoint PreviousPosition;
    float BornSeconds = 0.f;
    int SourceSeat = -1;
    int CreditedSeat = -1;
    bool bReflected = false;
    float Age = 0.f, StopAge = 0.f;
    FPoint Landing;
    bool bBoundary = false;
    void Trace(bool StoppedAtMuzzle = false);
};

struct FCourtEffect
{
    FPoint Position;
    float Radius;
    uint32_t Tick;
    enum EKind : uint8_t { Impact, Blast, CriticalImpact, ArtilleryLanding, SurfaceContact };
    EKind Kind;
    uint8_t Value;
    int8_t Team;
    float BornSeconds;
    float Duration() const
    {
        switch (Kind)
        {
        case Blast: return .46f;
        case ArtilleryLanding: return .25f;
        case SurfaceContact: return .17f;
        default: return .52f;
        }
    }
};

struct FWarning
{
    FPoint Center;
    float Radius = 0;
    float Delay = 0;
    int Team = -1;
    float Duration = 0;
    FPoint Origin;
    uint8_t Port = 0;
    bool bArtillery = false;
};

class FSportMatch
{
public:
    static constexpr int MaxPlayers = 8;
    static constexpr int MaxShots = 512;
    static constexpr float StepSeconds = 1.f / 60.f;
    static constexpr float RuleSeconds = 1.f / FMatchScoreboard::StepsPerSecond;
    explicit FSportMatch(int TeamSize = 2);
    FSportMatch(int Home, int Away, int GoalsToWin = FMatchScoreboard::GoalLimit);
    int TeamCount(int Team) const { return Team == 0 ? HomeSize : PlayerCount - HomeSize; }
    int TeamStart(int Team) const { return Team == 0 ? 0 : HomeSize; }
    static void AdvanceMovement(FChallenger& Player, const FSeatCommand& Command, bool Carrying = false, const FChallenger* Roster = nullptr, int Count = 0);
    void StepLocal(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats, IMatchPoseEvaluator* Poses = nullptr);
    uint32_t LocalStepCount() const { return LocalSteps; }
    float LocalSeconds() const { return LocalSteps * RuleSeconds; }
    void Step(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats, IMatchPoseEvaluator* Poses = nullptr);
    const FChallenger& Player(int Index) const { return Players[Index]; }
    void WriteChallengerDrawing(int Seat, const FChallengerPose& Pose, float Time, float (&Channels)[32]) const;
    void CompleteChallengerPose(int Seat, const FChallengerSockets& Sockets);
    float ElapsedSeconds() const { return SimulationSeconds; }
    float OfferAge() const { return std::max(0.f, SimulationSeconds - 30.f * OfferRevision); }
    uint32_t StockChangedTick() const { return OfferTick; }
    FBall SampleLocalBall(float Fraction) const;
    const FBall& Ball() const { return MatchBall; }
    const FProjectile& Projectile(int Index) const { return Shots[Index]; }
    int NumShots() const { return ShotCount; }
    const std::vector<FProjectile>& ExpiringShots() const { return FadingShots; }
    static constexpr float ProjectileFadeSeconds = .35f;
    const FStadiumFleet& Fleet() const { return Robots; }
    void EnableFleet(bool Enabled) { bFleetEnabled = Enabled; }
    void Reinforce(bool Enabled) { Robots.SetReinforced(Enabled); }
    void ApplyPreparation(const FMatchPreparation& Setup);
    void PreparePressure();
    void SeedRules(int32_t Seed) { DamageRandom = FMatchRandom(Seed); RefereeRandom = FMatchRandom(Seed); }
    void Fire(FPoint Start, FPoint Velocity, int Team, float Life, int Style = 0, float Radius = .19f, int SourceSeat = -1, int Deployer = -1, bool StoppedAtMuzzle = false);
    const FSportEmitter& Emitter(int Index) const { return Emitters[Index]; }
    int NumEmitters() const { return EmitterCount; }
    int NumEffects() const { return EffectCount; }
    const FCourtEffect& Effect(int Index) const { return Effects[Index]; }
    int NumWarnings() const { return WarningCount; }
    const FWarning& Warning(int Index) const { return Warnings[Index]; }
    void Warn(FPoint At, float Radius, float Delay, int Team);
    void WarnArtillery(FPoint Launch, FPoint Target, int Port);
    void PushPlayer(int Seat,FPoint Offset);
    int ApplyDamage(int Seat, int Amount, int CreditedSeat = -1, bool FacingReflector = false);
    void RideAmbulance(int Seat, FPoint Position);
    void SetRescueTransfer(int Seat, float Progress) { Players[Seat].RescueTransfer = Progress; }
    void Transport(int Seat, FPoint Position, bool bArrived);
    bool SetLockerApproach(int Seat);
    int NumPlayers() const { return PlayerCount; }
    int Scorer() const { return LastScorer; }
    int LeadingDefender() const { return DefensiveLeader; }
    int GoalFinisher() const { return Finisher; }
    int GoalAssistant() const { return Assistant; }
    const FLockerRoom& Room(int Team) const { return Rooms[Team]; }
    uint32_t GoalTick() const { return LastGoal; }
    float GoalAge() const { return SimulationSeconds - LastGoalTime; }
    bool WaitingForKickoff() const { return RestartRemaining > 0.f; }
    bool DeliveringBall() const { return !IsFinished() && WaitingForKickoff() && RestartRemaining <= 1.25f; }
    float RestartSeconds() const { return RestartRemaining; }
    int RestartTeam() const { return RestartPickupTeam; }
    bool ReturnPropulsorsOpen() const;
    bool DoorOpen(int Index) const;
    float GoalHeightOnCourt() const { return ImpactY; }
    const FCampBallExit& LastCampExit() const { return LastBallExit; }
    int Score(int Team) const { return Scoreboard.Score(Team); }
    const FMatchScoreboard& Result() const { return Scoreboard; }
    void SetEndlessPractice(bool Enabled) { Scoreboard.SetPractice(Enabled); }
    bool IsFinished() const { return Scoreboard.Winner() >= 0; }
    uint32_t FinishTick() const { return FinishedAtTick; }
    uint32_t Tick() const { return TickNumber; }
private:
    void Kickoff();
    FSeatCommand BotCommand(int Index);
    void ReviewRoles(int Team);
    int ClosestEnemy(int Team,FPoint Position,float Range,FPoint& Point) const;
    FTeamTacticsView TacticsView() const { return {Players.data(), HomeSize, PlayerCount, MatchBall, SimulationSeconds, DeliveringBall()}; }
    FTeamRoles Roles[2];
    FBotDecision Decisions[MaxPlayers];
    float SimulationSeconds = 0;
    IMatchPoseEvaluator* ActivePoses = nullptr;
    void ResolveChallengerSockets(int Seat);
    void AdvanceRules(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats, IMatchPoseEvaluator* Poses);
    static void AdvanceMovementHalf(FChallenger& Player, const FSeatCommand& Command, FPoint Look, bool Carrying, const FChallenger* Roster, int Count);
    void MovePlayer(int Index, const FSeatCommand& Command, bool Human);
    void AdvanceBall(const std::array<FSeatCommand, MaxPlayers>& Input);
    void ReturnBallFromCamp(FPoint Contact, float Height);
    void ReleaseBall(int Carrier, uint8_t Kind);
    void LaunchBall(int Carrier);
    void TakeBall(int Seat, const FSeatCommand& Input, bool Ground);
    int SelectReceiver(int Carrier, int Current, int Direction) const;
    void ResolveContacts();
    void UpdateLeadingDefender();
    FPoint ResolveAimDirection(int Seat, const FSeatCommand& Command, bool Human);
    bool TargetPoint(int Seat, int Id, FPoint& Point) const;
    int SelectTarget(int Seat, int Current, FPoint Direction, bool Redirect, float Range) const;
    void AddEffect(FPoint Position, float Radius, FCourtEffect::EKind Kind, int Value, int Team = -1);
    void Blast(FPoint Position, float Radius, int Team, int CreditedSeat = -1, int DirectPlayer = -1, int DirectRobot = -1,
               int ArtilleryPort = -1);
    void AdvanceShots();
    void UseEmitter(int Seat, const FSeatCommand& Input, bool FireEdge);
    void AdvanceEmitters();
    void RemoveEmitter(int Index);
    std::array<FSportEmitter, MaxPlayers * 3> Emitters {};
    int EmitterCount = 0;
    void HitPlayer(int Seat, FPoint Contact, int CreditedSeat, bool FacingReflector = false);
    void HitRobot(int Index, FPoint Contact, bool Blocked = false);
    int RollDamage();
    FMatchRandom DamageRandom, RefereeRandom;
    void EnforceGoalArea(int Seat);
    void EnforceRestartCircle(FChallenger& Player);
    void RecordReturnPropulsorSeats();
    void TryReturnPropulsor(int Seat, FPoint Move);
    FPoint EjectionLanding(FPoint Edge, float AttackSide);
    void EjectCarrier(int Seat, FPoint Edge, FPoint Landing);
    void AdvanceWarnings();
    bool VisitLocker(int Seat, const FSeatCommand& Command);
    std::array<EAiLevel, 2> TeamLevels {EAiLevel::Medium, EAiLevel::Medium};
    FStadiumFleet Robots;
    uint32_t FinishedAtTick = 0;
    bool bFleetEnabled = true;
    std::array<FLockerRoom, 2> Rooms;
    std::array<FWarning, 64> Warnings {};
    int WarningCount = 0;
    std::array<FChallenger, MaxPlayers> Players {};
    std::array<FProjectile, MaxShots> Shots {};
    std::vector<FProjectile> FadingShots;
    FBall MatchBall;
    float LastCarrySeconds = 0.f;
    FCampBallExit LastBallExit;
    FBall PreviousBall;
    bool bBallWasWaiting = false;
    FMatchScoreboard Scoreboard;
    int LastScorer = -1;
    int DefensiveLeader = -1;
    int Finisher = -1;
    int Assistant = -1;
    int RestartPickupTeam = -1;
    uint8_t ReturnPropulsorSeats = 0;
    uint32_t LastGoal = 0;
    float ImpactY = 0;
    float LastGoalTime = -100.f, RestartRemaining = 0.f;
    float LockerDoorUntil[2] {};
    int OfferRevision = 0;
    uint32_t OfferTick = 0;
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
