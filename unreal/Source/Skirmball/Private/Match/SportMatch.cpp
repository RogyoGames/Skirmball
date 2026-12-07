#include "SportMatch.h"
#include "SportCourt.h"
#include <limits>

namespace Skirmball
{
namespace
{
FPoint Direction(FPoint Delta, FPoint Fallback)
{
    const float Squared = Delta.LengthSquared();
    return Squared > .0001f ? Delta * (1.f / std::sqrt(Squared)) : Fallback;
}

float AttackSign(int Team) { return Team == 0 ? 1.f : -1.f; }
}

FSportMatch::FSportMatch(int TeamSize) : FSportMatch(TeamSize, TeamSize) {}

FSportMatch::FSportMatch(int Home, int Away) : HomeSize(std::clamp(Home, 1, 4)), PlayerCount(HomeSize + std::clamp(Away, 1, 4))
{
    Rooms = {FLockerRoom(TeamCount(0)), FLockerRoom(TeamCount(1))};
    Kickoff();
}

void FSportMatch::ApplyPreparation(const FMatchPreparation& Setup)
{
    TeamLevels = {Setup.Levels[0], Setup.Levels[1]};
    Robots.Configure(Setup.Fleet, Setup.Levels[2]);
    for (int I = 0; I < PlayerCount; ++I)
    {
        const int Team = Players[I].Team;
        Players[I].Kit = Setup.Kits[Team][I - TeamStart(Team)];
    }
}

void FSportMatch::Kickoff()
{
    MatchBall = {};
    ShotCount = 0;
    for (int I = 0; I < PlayerCount; ++I)
    {
        const int Team = I < HomeSize ? 0 : 1;
        const int Number = I - TeamStart(Team);
        const float Side = -AttackSign(Team);
        auto& Player = Players[I];
        const auto Equipment = Player.Kit;
        Player = {};
        Player.Kit = Equipment;
        Player.Team = Team;
        Player.Facing = Player.Sight = {-Side, 0};
        Player.Position = {Side * 32.f * (Number == 0 ? .23f : Number == 1 ? .46f : .66f),
            Side * (Number % 2 == 0 ? 1.f : -1.f) * (2.6f + Number * 1.35f)};
        Player.Previous = Player.Position;
    }
}

FSeatCommand FSportMatch::BotCommand(int Index) const
{
    const auto& Player = Players[Index];
    const FPoint Goal {32.f * AttackSign(Player.Team), 0};
    FSeatCommand Result;
    const EAiLevel Level = TeamLevels[Player.Team];
    if (Level == EAiLevel::Inactive) { return Result; }
    const float Lead = Level == EAiLevel::Low ? 0.f : Level == EAiLevel::High ? .24f : .09f;
    FPoint Target = MatchBall.Position + MatchBall.Velocity * Lead;
    if (MatchBall.Carrier == Index)
    {
        Target = Goal;
        if ((Goal - Player.Position).LengthSquared() < 65.f)
        {
            if (MatchBall.Charge == 0) { Result.Pressed = Shot; }
            if (MatchBall.ChargeSeconds > .3f) { Result.Released = Shot; }
        }
    }
    else if (MatchBall.Carrier >= 0 && Players[MatchBall.Carrier].Team == Player.Team)
    {
        Target = {std::clamp(MatchBall.Position.X + AttackSign(Player.Team) * 5.f,-26.f,26.f),
                  (Index % 2 == 0 ? 1.f : -1.f) * 5.f};
    }
    else if (Level != EAiLevel::Low && MatchBall.Carrier >= 0 && (Target - Player.Position).LengthSquared() < 3.f)
    {
        Result.Pressed = Dash;
    }
    Result.Move = Direction(Target - Player.Position, {});
    Result.Aim = Direction(Goal - Player.Position, Player.Facing);
    return Result;
}

void FSportMatch::MovePlayer(int Index, const FSeatCommand& Command)
{
    auto& Player = Players[Index];
    Player.Previous = Player.Position;
    if (!Player.bInLocker) { Player.Personal.Advance(StepSeconds, Player.Health > 0, Player.Health); }
    Player.Focus = Command.Focus;
    if (!Player.Health) { return; }
    Player.RoomDelay = std::max(0.f, Player.RoomDelay - StepSeconds);
    const int Selector = std::clamp<int>(Command.Receiver, -1, 1);
    if (Selector != 0 && Selector != Player.PreviousSelector)
    {
        const int Size = TeamCount(Player.Team);
        const int Base = TeamStart(Player.Team);
        int Current = Player.Receiver >= 0 ? Player.Receiver - Base : Index - Base;
        for (int I = 0; I < Size; ++I)
        {
            Current = (Current + Selector + Size) % Size;
            const auto& Candidate = Players[Base + Current];
            if (Base + Current != Index && Candidate.Health && !Candidate.bInLocker) { Player.Receiver = Base + Current; break; }
        }
    }
    Player.PreviousSelector = Selector;
    if (Command.Pressed & CycleLeft) { Player.Kit.Cycle(-1); }
    if (Command.Pressed & CycleRight) { Player.Kit.Cycle(1); }
    if (VisitLocker(Index, Command)) { return; }
    Player.ShotCooldown = std::max(0.f,Player.ShotCooldown-StepSeconds);
    Player.bGuard = MatchBall.Carrier != Index && (Command.Held & Through) && MatchBall.Thrower != Index;
    if (Player.bGuard && MatchBall.Carrier >= 0 && Players[MatchBall.Carrier].Team != Player.Team)
        { Player.Sight = Direction(Players[MatchBall.Carrier].Position-Player.Position,Player.Sight); }
    AdvanceMovement(Player, Command, MatchBall.Carrier == Index, Players.data(), PlayerCount);
    if (Player.bGuard) { return; }
    const auto Capacity = Player.Kit.Active();
    if (Command.FocusPressed) { Player.Personal.Toggle(Capacity); }
    const bool IsGun = Capacity == ECapacity::Rifle || Capacity == ECapacity::Pistol ||
                       Capacity == ECapacity::Grenade || Capacity == ECapacity::Sniper;
    if (IsGun && (Player.Cover < 0 || Player.bPeeking) && (Command.Held & EAction::Fire) && Player.ShotCooldown == 0.f && ShotCount < MaxShots)
    {
        Player.WeaponTick = TickNumber;
        if (Capacity == ECapacity::Grenade) { Warn(Player.Position + Player.Facing * 7.f, 2.2f, .65f, Player.Team, 2); }
        else { Fire(Player.Position + Player.Facing * .55f, Player.Facing * (Capacity == ECapacity::Sniper ? 34.f : 17.f), Player.Team, Capacity == ECapacity::Sniper ? 3 : 1, 2.f); }
        Player.ShotCooldown = Capacity == ECapacity::Rifle ? .18f : .45f;
    }
}

void FSportMatch::AdvanceShots()
{
    for (int I = ShotCount - 1; I >= 0; --I)
    {
        auto& ShotState = Shots[I];
        const FPoint End = ShotState.Position + ShotState.Velocity * StepSeconds;
        float First = 2.f;
        int Hit = -1;
        for (int J = 0; J < PlayerCount; ++J)
        {
            const auto& Player = Players[J];
            float At;
            if (Player.Health && !Player.bInLocker && Player.Team != ShotState.Team &&
                FirstContact(ShotState.Position, End, Player.Previous, Player.Position, .67f, At) && At < First)
            {
                Hit = J;
                First = At;
            }
        }
        int RobotHit = -1;
        if (ShotState.Team >= 0)
        {
            for (int J = 0; J < Robots.Count(); ++J)
            {
                const auto& Robot = Robots.Unit(J);
                float At;
                if (Robot.Health > 0 && FirstContact(ShotState.Position, End, Robot.Position, Robot.Position, .65f, At) && At < First)
                {
                    Hit = -1; RobotHit = J; First = At;
                }
            }
        }
        if (Hit >= 0)
        {
            const bool Reflected = Players[Hit].Personal.Reflector > 0;
            DamagePlayer(Hit, ShotState.Damage);
            if (Reflected)
            {
                ShotState.Team = Players[Hit].Team;
                ShotState.Velocity = ShotState.Velocity * -1.f;
                ShotState.SecondsLeft -= StepSeconds;
                continue;
            }
        }
        if (RobotHit >= 0) { Robots.Hit(RobotHit, ShotState.Damage); }
        ShotState.Position = End;
        ShotState.SecondsLeft -= StepSeconds;
        if (Hit >= 0 || RobotHit >= 0 || ShotState.SecondsLeft <= 0.f) { Shots[I] = Shots[--ShotCount]; }
    }
}

void FSportMatch::ReleaseBall(int Carrier, uint8_t Kind)
{
    auto& Ball = MatchBall;
    const auto& Player = Players[Carrier];
    const float Power = std::clamp(Ball.ChargeSeconds / .65f, 0.f, 1.f);
    FPoint Ray = Player.Facing;
    float Speed = (310.f + 710.f * Power) * .045f;
    float Distance = (82.f + 244.f * Power) * .045f;
    if (Kind == Pass)
    {
        float Best = std::numeric_limits<float>::max();
        for (int I = 0; I < PlayerCount; ++I)
        {
            const FPoint Delta = Players[I].Position - Player.Position;
            if (I != Carrier && Players[I].Team == Player.Team && Players[I].Health && !Players[I].bInLocker && (I == Player.Receiver || Delta.LengthSquared() < Best))
            {
                Best = Delta.LengthSquared();
                Ray = Direction(Delta, Ray);
                Distance = std::sqrt(Best);
                if (I == Player.Receiver) { break; }
            }
        }
        Speed = (350.f + 760.f * Power) * .045f;
    }
    else if (Kind == Clear) { Distance = (175.f + 305.f * Power) * .045f; Speed = 525.f * .045f; }
    else if (Kind == Shot)
    {
        Distance = (240.f + 330.f * Power) * .045f;
        Speed = (435.f + 1025.f * Power) * .045f;
    }
    auto& Thrower = Players[Carrier];
    Thrower.GestureTick = TickNumber;
    Thrower.Gesture = Kind == Pass ? 1 : Kind == Through ? 2 : Kind == Shot ? 3 : 4;
    Thrower.GesturePower = static_cast<uint8_t>(Power * 255.f);
    Thrower.ThrowDirection = Ray;
    Ball.Velocity = Ray * Speed;
    Ball.FlightDuration = std::max(StepSeconds, Distance / Speed);
    Ball.FlightSeconds = Ball.FlightDuration;
    Ball.FlightAge = 0;
    Ball.Height = 0;
    Ball.FlightKind = Kind;
    const float DistanceFactor = Kind == Through ? .063f : Kind == Pass ? .032f : .015f;
    const float Gravity = (Kind == Through ? 248.f : Kind == Shot ? 140.f : 195.f) * .045f;
    const float Rise = Kind == Clear ? std::min((17.f + 45.f * Power) * .045f, .17f * Distance) :
        std::min(Distance * .095f, std::min(1.35f, std::max(Distance * DistanceFactor, Ball.FlightDuration * Ball.FlightDuration * Gravity / 8.f)));
    Ball.Peak = Rise * 1.65f;
    Ball.Thrower = Carrier;
    Ball.Carrier = -1;
    Ball.Charge = 0;
    Ball.ChargeSeconds = 0;
}

void FSportMatch::AdvanceBall(const std::array<FSeatCommand, MaxPlayers>& Input)
{
    auto& Ball = MatchBall;
    if (Ball.Carrier >= 0)
    {
        const int PreviousCarrier = Ball.Carrier;
        for (int I = 0; I < PlayerCount; ++I)
        {
            auto& Defender = Players[I];
            const auto& Carrier = Players[PreviousCarrier];
            float At;
            if (Defender.Team != Carrier.Team && !Defender.bInLocker && Defender.Health && Defender.bAdvancedByDash && !(Defender.DashContacts & (1u << PreviousCarrier)) &&
                FirstContact(Defender.Previous, Defender.Position, Carrier.Previous, Carrier.Position, 1.05f, At))
            {
                Defender.DashContacts |= 1u << PreviousCarrier;
                const float StepDistance = std::sqrt((Defender.Position - Defender.Previous).LengthSquared());
                if (Defender.DashTravel - (1.f - At) * StepDistance < 2.09f) { continue; }
                Ball.Carrier = I;
                Ball.Charge = 0;
                Ball.ChargeSeconds = 0;
                break;
            }
        }
        const int Carrier = Ball.Carrier;
        const auto& Cmd = Input[Carrier];
        Ball.Position = Players[Carrier].Position;
        if (!Ball.Charge)
        {
            for (const uint8_t Kind : {Pass, Through, Shot, Clear})
            {
                if (Cmd.Pressed & Kind) { Ball.Charge = Kind; break; }
            }
        }
        if (Ball.Charge)
        {
            Ball.ChargeSeconds += StepSeconds;
            if (Cmd.Released & Ball.Charge) { ReleaseBall(Carrier, Ball.Charge); }
        }
        return;
    }
    const FPoint Start = Ball.Position;
    const float Seconds = std::min(StepSeconds, Ball.FlightSeconds);
    const FPoint End = Start + Ball.Velocity * Seconds;
    const float OldZ = Ball.Height;
    Ball.FlightAge += StepSeconds;
    const float T = Ball.FlightDuration > 0 ? std::clamp(Ball.FlightAge / Ball.FlightDuration,0.f,1.f) : 1.f;
    Ball.Height = 4.f * Ball.Peak * T * (1.f - T);
    float MinT = 0.f, MaxT = 1.f;
    if (Ball.FlightKind == Clear)
    {
        constexpr float Reach = .81f;
        if (OldZ > Reach && Ball.Height > Reach) { MinT = 2.f; }
        else if (OldZ > Reach) { MinT = (OldZ - Reach) / (OldZ - Ball.Height); }
        else if (Ball.Height > Reach) { MaxT = (Reach - OldZ) / (Ball.Height - OldZ); }
    }
    float Earliest = 2.f;
    int Catcher = -1;
    for (int I = 0; I < PlayerCount; ++I)
    {
        float At;
        const auto& P = Players[I];
        if (!P.Health || P.bInLocker || (Ball.Thrower == I && Ball.FlightAge < .19f) || MinT > MaxT) { continue; }
        const FPoint Motion = P.Position - P.Previous;
        if (FirstContact(Start+(End-Start)*MinT, Start+(End-Start)*MaxT,
            P.Previous+Motion*MinT, P.Previous+Motion*MaxT, .855f, At))
        {
            At = MinT + At * (MaxT-MinT);
            if (At < Earliest) { Earliest = At; Catcher = I; }
        }
    }
    constexpr float ScoringPlane = 32.f + .37f;
    if (std::abs(End.X) >= ScoringPlane && std::abs(Start.X) <= ScoringPlane && End.X != Start.X)
    {
        const float GoalTime = (std::copysign(ScoringPlane, End.X) - Start.X) / (End.X - Start.X);
        const float GoalY = Start.Y + (End.Y - Start.Y) * GoalTime;
        if (std::abs(GoalY) < 3.5f-.37f && Ball.Height < 2.8f && GoalTime <= Earliest)
        {
            LastScorer = End.X > 0.f ? 0 : 1;
            ++Scores[LastScorer];
            LastGoal = TickNumber;
            ImpactY = GoalY;
            Ball.Position = Start + (End-Start)*GoalTime;
            Ball.Velocity = {}; Ball.FlightSeconds = 0; Ball.Height = 0;
            return;
        }
    }
    Ball.Position = End;
    Ball.FlightSeconds = std::max(0.f, Ball.FlightSeconds - Seconds);
    if (Catcher >= 0)
    {
        Ball.Carrier = Catcher;
        Ball.Position = Players[Catcher].Position;
        Ball.FlightSeconds = 0;
    }
    if (Ball.FlightSeconds <= 0.f)
    {
        Ball.Velocity = {};
        Ball.Position.X = std::clamp(Ball.Position.X, -31.8f, 31.8f);
        Ball.Position.Y = std::clamp(Ball.Position.Y, -18.8f, 18.8f);
    }
}

void FSportMatch::Fire(FPoint Start, FPoint Velocity, int Team, int Damage, float Life)
{
    if (ShotCount < MaxShots) { Shots[ShotCount++] = {Start, Velocity, Team, Life, Damage}; }
}

void FSportMatch::Warn(FPoint At, float Radius, float Delay, int Team, int Damage)
{
    if (WarningCount < static_cast<int>(Warnings.size())) { Warnings[WarningCount++] = {At, Radius, Delay, Team, Damage}; }
}

void FSportMatch::DamagePlayer(int Seat, int Damage)
{
    auto& Player = Players[Seat];
    if (!Player.Health || Player.Personal.Absorb(Damage)) { return; }
    Player.Health = std::max(0, Player.Health - Damage);
    if (!Player.Health) { Player.Personal.Healing = false; Player.bGuard = false; }
    if (!Player.Health && MatchBall.Carrier == Seat) { MatchBall = {}; MatchBall.Position = Player.Position; }
}

void FSportMatch::Transport(int Seat, FPoint Position, bool bArrived)
{
    auto& Player = Players[Seat];
    Player.Previous = Player.Position;
    Player.Position = Position;
    if (bArrived) { Player.Health = 6; Player.Personal.Recover(); Player.Velocity = {}; }
}

void FSportMatch::AdvanceWarnings()
{
    for (int I = WarningCount - 1; I >= 0; --I)
    {
        auto& Warning = Warnings[I];
        Warning.Delay -= StepSeconds;
        if (Warning.Delay > 0.f) { continue; }
        for (int S = 0; S < PlayerCount; ++S)
        {
            const auto& Player = Players[S];
            if (Player.Team != Warning.Team && !Player.bInLocker &&
                (Player.Position - Warning.Center).LengthSquared() <= Warning.Radius * Warning.Radius) { DamagePlayer(S, Warning.Damage); }
        }
        Warnings[I] = Warnings[--WarningCount];
    }
}

bool FSportMatch::VisitLocker(int Seat, const FSeatCommand& Command)
{
    auto& Player = Players[Seat];
    auto& Room = Rooms[Player.Team];
    const FPoint Door = FSportCourt::Gate(4 + Player.Team);
    const FPoint Inward = FSportCourt::Inward(4 + Player.Team);
    if (Player.bInLocker)
    {
        Player.Position = Room.Walk(Player.Position + Command.Move.Limited() * (5.f * StepSeconds));
        if (Command.Pressed & Pass) { Room.Buy(Seat - TeamStart(Player.Team), Player.Position, Player.Kit); }
        if (Player.RoomDelay <= 0.f && std::abs(Player.Position.X) < 1.3f &&
            Player.Position.Y < -.5f * Room.Height() + .85f && Command.Move.Y < -.2f)
        {
            Player.bInLocker = false;
            Player.Position = Door + Inward * 3.1f;
            Player.Velocity = {}; Player.RoomDelay = .6f;
        }
        return true;
    }
    const FPoint Delta = Player.Position - Door;
    const float Normal = Delta.Dot(Inward);
    const float Tangent = Delta.Dot({-Inward.Y, Inward.X});
    if (MatchBall.Carrier != Seat && Player.RoomDelay <= 0.f && std::abs(Tangent) < 1.85f && Normal >= 0.f && Normal < 2.9f &&
        ((Command.Pressed & Pass) || (Normal < 1.6f && Command.Move.Dot(Inward) < -.2f)))
    {
        Player.bInLocker = true;
        Player.Position = {0, -.5f * Room.Height() + 1.6f};
        Player.Velocity = {}; Player.RoomDelay = .55f;
        return true;
    }
    return false;
}

void FSportMatch::PreparePressure()
{
    Robots.PreparePressure();
    while (ShotCount < 510)
    {
        const int I = ShotCount;
        Fire({-28.f + (I % 47) * 1.2f, -16.f + (I % 35) * .9f}, {1.f, .2f}, -1, 1, 2.3f);
    }
}

void FSportMatch::Step(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats)
{
    ++TickNumber;
    if (IsFinished()) { return; }
    auto Commands = Input;
    for (int I = 0; I < PlayerCount; ++I)
    {
        if (!(HumanSeats & (1u << I))) { Commands[I] = BotCommand(I); }
        MovePlayer(I, Commands[I]);
    }
    AdvanceShots();
    AdvanceWarnings();
    if (bFleetEnabled) { Robots.Step(*this); }
    if (TickNumber % 1800 == 0) { for (auto& Room : Rooms) { Room.Refresh(); } }
    if (LastScorer >= 0 && TickNumber-LastGoal < 195) { return; }
    if (LastScorer >= 0 && TickNumber-LastGoal == 195) { MatchBall = {}; }
    AdvanceBall(Commands);
}
}
