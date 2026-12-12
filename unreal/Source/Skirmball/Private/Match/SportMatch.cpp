#include "SportMatch.h"
#include "MatchMath.h"
#include "SportCourt.h"
#include "WeaponDefinition.h"
#include <bitset>
#include <limits>

namespace Skirmball
{
namespace
{

float AttackSign(int Team) { return Team == 0 ? 1.f : -1.f; }
}

FSportMatch::FSportMatch(int TeamSize) : FSportMatch(TeamSize, TeamSize) {}

FSportMatch::FSportMatch(int Home, int Away, int GoalsToWin)
    : Scoreboard(std::max(1, GoalsToWin)), HomeSize(std::clamp(Home, 1, 4)), PlayerCount(HomeSize + std::clamp(Away, 1, 4))
{
    FadingShots.reserve(64);
    Rooms = {FLockerRoom(TeamCount(0), 0), FLockerRoom(TeamCount(1), 1)};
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
    ReturnPropulsorSeats = 0;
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

FSeatCommand FChallengerBotView::ChooseCommand(EAiLevel Level) const
{
    const FPoint Goal {32.f * AttackSign(Team), 0};
    FSeatCommand Result;
    if (Level == EAiLevel::Inactive) { return Result; }
    const float Lead = Level == EAiLevel::Low ? 0.f : Level == EAiLevel::High ? .24f : .09f;
    FPoint Target = Ball.Position + Ball.Velocity * Lead;
    if (Ball.Carrier == Seat)
    {
        Target = Goal;
        if ((Goal - Position).LengthSquared() < 65.f)
        {
            if (Ball.Charge == 0) { Result.Pressed = Shot; }
            if (Ball.ChargeSeconds > .3f) { Result.Released = Shot; }
            else { Result.Held = Shot; }
        }
    }
    else if (CarrierTeam == Team)
    {
        Target = {std::clamp(Ball.Position.X + AttackSign(Team) * 5.f,-26.f,26.f),
                  (Seat % 2 == 0 ? 1.f : -1.f) * 5.f};
    }
    else if (Level != EAiLevel::Low && Ball.Carrier >= 0 && (Target - Position).LengthSquared() < 3.f)
    {
        Result.Pressed = Dash;
    }
    Result.Move = UnitDirection(Target - Position, {});
    Result.Aim = UnitDirection(Goal - Position, Facing);
    return Result;
}

void FSportMatch::MovePlayer(int Index, const FSeatCommand& Command, bool Human)
{
    auto& Player = Players[Index];
    const bool FireEdge = (Command.Held & EAction::Fire) && !Player.bFireHeld;
    Player.bFireHeld = (Command.Held & EAction::Fire) != 0;
    Player.WeaponAge += RuleSeconds;
    Player.GestureAge += RuleSeconds;
    Player.Previous = Player.Position;
    if (!Player.bInLocker) { Player.Personal.Advance(RuleSeconds, !Player.IsDown(), Player.Health); }
    Player.Focus = Command.Focus;
    if (Player.IsDown())
    {
        if (!Player.bTransported && Player.DownAge < .39f)
        {
            const auto FallPhase = [](float Age) {
                const float T = std::clamp((Age - .045f) / .30f, 0.f, 1.f);
                return T * (T * (3.f - 2.f * T));
            };
            const float Slide = .22f * (FallPhase(Player.DownAge + RuleSeconds) - FallPhase(Player.DownAge));
            PushPlayer(Index, Player.FallDirection * Slide);
        }
        Player.DownAge += RuleSeconds;
        return;
    }
    Player.DownAge = 0.f;
    Player.SwitchCooldown = std::max(0.f, Player.SwitchCooldown - RuleSeconds);
    if ((Player.bInLocker || Player.SwitchCooldown <= 0.f) && (Command.Pressed & (CycleLeft | CycleRight)) && (Player.bInLocker || !(Command.Held & EAction::Fire)))
    {
        if (Command.Pressed & CycleLeft) { Player.Kit.Cycle(-1); }
        if (Command.Pressed & CycleRight) { Player.Kit.Cycle(1); }
        Player.SwitchCooldown = .12f;
    }
    if (Player.bInLocker) { VisitLocker(Index, Command); return; }
    Player.bGuard = MatchBall.Carrier != Index && (Command.Held & Through) && (MatchBall.Thrower != Index || !MatchBall.bRequireRelease);
    if (Player.Kit.Active() == ECapacity::Drone && Command.FocusPressed)
    {
        Player.DroneMode = (Player.DroneMode + 1) % 3;
    }
    FPoint Look;
    if (Player.bGuard)
    {
        Player.Lock = -1;
        const FPoint BallAt = DeliveringBall() ? FPoint{} : MatchBall.Position;
        const FPoint Facing = Player.Facing, Target = UnitDirection(BallAt - Player.Position, Facing);
        const float Turn = MatchMath::Atan2(Facing.X * Target.Y - Facing.Y * Target.X, Facing.Dot(Target))
            * (1.f - MatchMath::Exp(-17.f * RuleSeconds));
        Look = {Facing.X * MatchMath::Cos(Turn) - Facing.Y * MatchMath::Sin(Turn), Facing.X * MatchMath::Sin(Turn) + Facing.Y * MatchMath::Cos(Turn)};
        Player.bGroundAim = Player.bWeaponCursor = Player.bCursorHeld = Player.bManualCursor = Player.bAimFlick = false;
    }
    else { Look = ResolveAimDirection(Index, Command, Human); }
    const bool WasJumping = Player.CentreJump.StepsLeft > 0;
    AdvanceMovementHalf(Player, Command, Look, MatchBall.Carrier == Index, Players.data(), PlayerCount);
    if (!WasJumping)
    {
        TryReturnPropulsor(Index, Command.Move);
    }
    if (Player.ImpulseSeconds > 0)
    {
        if (!WasJumping && Player.CentreJump.StepsLeft == 0)
        {
            Player.Position = FSportCourt::Constrain(Player.Position + Player.Impulse * RuleSeconds, .49f);
        }
        Player.ImpulseSeconds -= RuleSeconds;
    }
    EnforceGoalArea(Index);
    if (VisitLocker(Index, Command) || Player.bGuard) { return; }
    const auto Capacity = Player.Kit.Active();
    if (Command.FocusPressed) { Player.Personal.Toggle(Capacity, Player.Health); }
    if (Capacity == ECapacity::Turret || Capacity == ECapacity::Drone) { UseEmitter(Index, Command, FireEdge); return; }
    const auto* Weapon = FWeaponDefinition::For(Capacity);
    if (!Weapon || !(Command.Held & EAction::Fire) || (Player.Cover >= 0 && !Player.bPeeking)
        || FSportCourt::IsInsideCamp(Player.Position) || ShotCount == MaxShots) { return; }
    const float Cadence = Capacity == ECapacity::Rifle ? Weapon->Interval : Capacity == ECapacity::Pistol ? .29f : .72f;
    if (Player.WeaponAge < Cadence) { return; }
    ResolveChallengerSockets(Index);
    FPoint Muzzle, Direction, LockedPoint;
    if (Player.HasOutlet(SimulationSeconds) && Player.Sockets.Direction.LengthSquared() > .99f)
    {
        Muzzle = Player.Position + Player.Sockets.Outlet;
        Direction = Player.Sockets.Direction;
    }
    else
    {
        Weapon->Barrel(Player.Position, Player.Sight, Player.WeaponAge, Muzzle, Direction);
    }
    const float MuzzleHit = FSportCourt::FirstShotContact(Player.Position, Muzzle);
    if (MuzzleHit <= 1.f) { Muzzle = Player.Position.InterpolateTo(Muzzle, MuzzleHit); }
    if (Player.bWeaponCursor) { Direction = UnitDirection(Player.WeaponCursor - Muzzle, Direction); }
    else if (TargetPoint(Index, Player.Lock, LockedPoint)) { Direction = UnitDirection(LockedPoint - Muzzle, Direction); }
    if (Capacity == ECapacity::Grenade)
    {
        const FPoint Target = Player.bGroundAim ? Player.GroundPoint : Player.Position + Direction * 4.59f;
        const FPoint Travel = Target - Muzzle;
        const float Duration = .23f + std::sqrt(Travel.LengthSquared()) / 19.35f;
        Fire(Muzzle, Travel * (1.f / Duration), Player.Team, Duration, Weapon->Style, .19f, Index, -1, MuzzleHit <= 1.f);
    }
    else
    {
        const float Life = std::max(18.f, Weapon->Range * 1.35f) / Weapon->Speed;
        Fire(Muzzle, Direction * Weapon->Speed, Player.Team, Life, Weapon->Style, Capacity == ECapacity::Pistol ? .13f : .19f, Index, -1, MuzzleHit <= 1.f);
    }
    Player.WeaponTick = TickNumber;
    Player.WeaponAge = 0.f;
    Player.LastDischarge = Capacity;
}

void FProjectile::Trace(bool StoppedAtMuzzle)
{
    const FPoint End = Position + Velocity * (Life - Age);
    const float Contact = StoppedAtMuzzle ? 0.f : FSportCourt::FirstShotContact(Position, End);
    bBoundary = Contact <= 1.f;
    const float Fraction = bBoundary ? Contact : 1.f;
    Landing = Position.InterpolateTo(End, Fraction);
    StopAge = Age + (Life - Age) * Fraction;
}

void FSportMatch::AdvanceShots()
{
    for (int I = static_cast<int>(FadingShots.size()) - 1; I >= 0; --I)
    {
        auto& Shot = FadingShots[I];
        Shot.PreviousPosition = Shot.Position;
        Shot.Position = Shot.Position + Shot.Velocity * std::clamp(Shot.StopAge - Shot.Age, 0.f, RuleSeconds);
        Shot.Age += RuleSeconds;
        if (Shot.Age >= Shot.StopAge) { Shot = FadingShots.back(); FadingShots.pop_back(); }
    }
    std::bitset<MaxShots> Consumed;
    int FirstConsumed = ShotCount;
    for (int I = ShotCount - 1; I >= 0; --I)
    {
        auto& ShotState = Shots[I];
        ShotState.PreviousPosition = ShotState.Position;
        const FPoint End = ShotState.Position + ShotState.Velocity * std::clamp(ShotState.StopAge - ShotState.Age, 0.f, RuleSeconds);
        ShotState.Age += RuleSeconds;
        float First = 2.f;
        int Hit = -1;
        for (int J = 0; J < PlayerCount; ++J)
        {
            const auto& Player = Players[J];
            float At;
            if (ShotState.SourceSeat == J)
            {
                const float Clearance = (ShotState.bReflected ? FChallenger::ReflectorRadius : .48f) + ShotState.Radius + .005f;
                if ((ShotState.Position - Player.Position).LengthSquared() <= Clearance * Clearance) { continue; }
                ShotState.SourceSeat = -1;
            }
            const bool FacingField = Player.Personal.Reflector() > 0 && Player.Sight.Dot(UnitDirection(ShotState.Velocity, Player.Sight) * -1.f) >= .24f;
            const float BodyRadius = FacingField ? FChallenger::ReflectorRadius : Player.Personal.Shield() > 0 ? 1.08f : .48f;
            if (!Player.IsDown() && !Player.bInLocker && !FSportCourt::IsInsideCamp(Player.Position) &&
                FirstContact(ShotState.Position, End, Player.Position, Player.Position, BodyRadius + ShotState.Radius, At) && At < First)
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
                if (Robot.Health > 0 && !Robot.bWaitingForGate && !FSportCourt::IsInsideCamp(Robot.Position) &&
                    FirstContact(ShotState.Position, End, Robot.Position, Robot.Position, .66f+ShotState.Radius, At) && At < First)
                {
                    Hit = -1; RobotHit = J; First = At;
                }
            }
        }
        if (Hit >= 0)
        {
            const bool Reflected = Players[Hit].Personal.Reflector() > 0 &&
                Players[Hit].Sight.Dot(UnitDirection(ShotState.Velocity, Players[Hit].Sight) * -1.f) >= .24f;
            HitPlayer(Hit, ShotState.Position.InterpolateTo(End, First), ShotState.CreditedSeat, Reflected);
            if (Reflected)
            {
                ShotState.Team = Players[Hit].Team;
                ShotState.SourceSeat = ShotState.CreditedSeat = Hit;
                ShotState.bReflected = true;
                ShotState.Position = ShotState.Position.InterpolateTo(End, First);
                ShotState.Velocity = Players[Hit].Sight * std::clamp(std::sqrt(ShotState.Velocity.LengthSquared()) * 1.6f, 10.35f, 60.f);
                ShotState.Trace();
                continue;
            }
        }
        if (RobotHit >= 0)
        {
            HitRobot(RobotHit, ShotState.Position.InterpolateTo(End, First), Robots.Unit(RobotHit).Blocks(ShotState.Velocity));
        }
        if (Hit < 0 && RobotHit < 0 && ShotState.Age < ShotState.StopAge)
        {
            ShotState.Position = End;
            continue;
        }
        const bool HitActor = Hit >= 0 || RobotHit >= 0;
        const FPoint Contact = HitActor ? ShotState.Position.InterpolateTo(End, First) : ShotState.Landing;
        if (ShotState.Style == 1) { Blast(Contact, 3.8f, ShotState.Team, ShotState.CreditedSeat, Hit, RobotHit); }
        else if (!HitActor && ShotState.bBoundary)
        {
            AddEffect(Contact, ShotState.Radius, FCourtEffect::SurfaceContact, ShotState.Style, ShotState.Team);
        }
        else if (!HitActor && FadingShots.size() < MaxShots)
        {
            const FPoint FadeEnd = Contact + ShotState.Velocity * ProjectileFadeSeconds;
            const float Fraction = std::min(1.f, FSportCourt::FirstShotContact(Contact, FadeEnd));
            ShotState.StopAge = ShotState.Life + ProjectileFadeSeconds * Fraction;
            ShotState.Position = Contact + ShotState.Velocity * std::clamp(ShotState.Age - ShotState.Life, 0.f, ProjectileFadeSeconds * Fraction);
            if (ShotState.Age < ShotState.StopAge) { FadingShots.push_back(ShotState); }
        }
        Consumed.set(I);
        FirstConsumed = I;
    }
    // Preserve insertion order: simultaneous hits consume the damage sequence newest first.
    int Kept = FirstConsumed;
    for (int I = FirstConsumed + 1; I < ShotCount; ++I)
    {
        if (!Consumed.test(I)) { Shots[Kept++] = Shots[I]; }
    }
    ShotCount = Kept;
}

void FSportMatch::Fire(FPoint Start, FPoint Velocity, int Team, float Life, int Style, float Radius, int SourceSeat, int Deployer, bool StoppedAtMuzzle)
{
    if (ShotCount >= MaxShots) { return; }
    auto& Round = Shots[ShotCount++];
    Round = {};
    Round.PreviousPosition = Round.Position = Start;
    Round.Velocity = Velocity;
    Round.Team = Team;
    Round.Life = Life;
    Round.Radius = Radius;
    Round.Id = NextShotId++;
    Round.Born = TickNumber;
    Round.BornSeconds = SimulationSeconds;
    Round.Style = static_cast<uint8_t>(Style);
    Round.SourceSeat = SourceSeat;
    Round.CreditedSeat = Deployer >= 0 ? Deployer : SourceSeat;
    Round.Trace(StoppedAtMuzzle);
}

void FSportMatch::Warn(FPoint At, float Radius, float Delay, int Team)
{
    if (!FSportCourt::IsInsideCamp(At) && WarningCount < static_cast<int>(Warnings.size()))
    {
        Warnings[WarningCount++] = {At, Radius, Delay, Team, Delay, At};
    }
}

void FSportMatch::WarnArtillery(FPoint Launch, FPoint Target, int Port)
{
    if (WarningCount >= static_cast<int>(Warnings.size())) { return; }
    const float Contact = FSportCourt::FirstShotContact(Launch, Target);
    if (Contact == 0.f) { return; }
    float Delay = .95f;
    if (Contact <= 1.f)
    {
        Target = Launch.InterpolateTo(Target, Contact);
        Delay = std::max(.001f, Delay * Contact);
    }
    Warnings[WarningCount++] = {Target, 1.5f, Delay, -1, Delay, Launch, static_cast<uint8_t>(Port), true};
}

int FSportMatch::RollDamage()
{
    return DamageRandom.Below(100) < 10 ? 30 : 15 + DamageRandom.Below(6);
}

void FSportMatch::HitRobot(int Index, FPoint Contact, bool Blocked)
{
    const int Damage = RollDamage();
    const int Before = Robots.Unit(Index).Health;
    Robots.Hit(Index, Blocked ? 0 : Damage);
    const int Removed = Before - Robots.Unit(Index).Health;
    AddEffect(Contact, .72f, Removed > 0 && Damage == 30 ? FCourtEffect::CriticalImpact : FCourtEffect::Impact, Removed);
}

void FSportMatch::HitPlayer(int Seat, FPoint Contact, int CreditedSeat, bool FacingReflector)
{
    auto& Player = Players[Seat];
    if (Player.IsDown() || Player.bInLocker) { return; }
    const int Roll = RollDamage();
    const int Removed = ApplyDamage(Seat, Roll, CreditedSeat, FacingReflector);
    AddEffect(Contact, .72f, Removed > 0 && Roll == 30 ? FCourtEffect::CriticalImpact : FCourtEffect::Impact, Removed);
}

int FSportMatch::ApplyDamage(int Seat, int Amount, int CreditedSeat, bool FacingReflector)
{
    if (Seat < 0 || Seat >= PlayerCount || Amount <= 0) { return 0; }
    auto& Player = Players[Seat];
    if (Player.IsDown() || Player.bInLocker) { return 0; }
    const int Removed = std::min(Player.Health, Player.Personal.Absorb(Amount, FacingReflector));
    if (Removed == 0) { return 0; }
    Player.Health -= Removed;
    if (Player.IsDown())
    {
        Player.FallDirection = UnitDirection(Player.Velocity, Player.Facing);
        Player.KnockoutTick = TickNumber;
        Player.KnockoutPosition = Player.Position;
        Player.KnockoutFacing = Player.Facing;
        Player.CentreJump = {};
        ReturnPropulsorSeats &= ~(1u << Seat);
        Player.DownAge = 0.f;
        Player.Personal.Healing = Player.bGuard = Player.bPeeking = false;
        Player.bGroundAim = Player.bWeaponCursor = Player.bManualCursor = Player.bCursorHeld = false;
        Player.Cover = Player.Lock = -1;
        ++Player.Stats.TimesKnockedOut;
        if (CreditedSeat >= 0 && CreditedSeat < PlayerCount && Players[CreditedSeat].Team != Player.Team)
        {
            ++Players[CreditedSeat].Stats.OpponentsKnockedOut;
        }
    }
    if (Player.IsDown() && MatchBall.Carrier == Seat)
    {
        MatchBall = {};
        ResolveChallengerSockets(Seat);
        MatchBall.Position = Player.BallCarryPosition(LastCarrySeconds);
        MatchBall.OrientationRadians = MatchMath::Atan2(Player.Facing.Y, Player.Facing.X) + .35f;
        MatchBall.SpinRadiansPerSecond = 3.45f;
        MatchBall.Velocity = Player.Velocity * .32f - FPoint{Player.Facing.Y, -Player.Facing.X} * 4.7f;
        MatchBall.Thrower = Seat;
        MatchBall.FlightAge = 0.f;
    }
    return Removed;
}

void FSportMatch::PushPlayer(int Seat,FPoint Offset)
{
    auto& Player=Players[Seat];
    if (Player.CentreJump.StepsLeft == 0)
    {
        Player.Position = FSportCourt::Constrain(Player.Position + Offset, .49f);
    }
}

bool FSportMatch::SetLockerApproach(int Seat)
{
    if (Seat < 0 || Seat >= PlayerCount || Players[Seat].IsDown() || MatchBall.Carrier == Seat) { return false; }
    FChallenger& Player = Players[Seat];
    const int Gate = 4 + Player.Team;
    Player.Place(FSportCourt::Gate(Gate) + FSportCourt::Inward(Gate) * 2.4f);
    Player.CrossLockerThreshold(false);
    return true;
}

void FSportMatch::Transport(int Seat, FPoint Position, bool bArrived)
{
    auto& Player = Players[Seat];
    Player.Place(Position);
    if (bArrived)
    {
        Player.bTransported = false;
        Player.Health = 1;
        Player.RescueTransfer = 0.f;
        Player.Personal.Recover();
        Player.ImpulseSeconds = 0;
        Player.LastMove = {};
    }
}

void FSportMatch::RideAmbulance(int Seat, FPoint Position)
{
    auto& Patient = Players[Seat];
    Patient.bTransported = true;
    Patient.Health = 0;
    Transport(Seat, Position, false);
}

void FSportMatch::AdvanceWarnings()
{
    for (int I = WarningCount - 1; I >= 0; --I)
    {
        auto& Warning = Warnings[I];
        Warning.Delay -= RuleSeconds;
        if (Warning.Delay > 0.f) { continue; }
        Blast(Warning.Center, Warning.Radius, Warning.Team, -1, -1, -1, Warning.bArtillery ? Warning.Port : -1);
        Warnings[I] = Warnings[--WarningCount];
    }
}

bool FSportMatch::DoorOpen(int Index) const
{
    return Index < 4 ? Robots.GateOpen(Index, SimulationSeconds) : LockerDoorUntil[Index - 4] > SimulationSeconds;
}

bool FSportMatch::VisitLocker(int Seat, const FSeatCommand& Command)
{
    auto& Player = Players[Seat];
    auto& Room = Rooms[Player.Team];
    if (Player.bInLocker)
    {
        const FPoint Move = Command.Move;
        const float Blend = 1.f - MatchMath::Exp(-17.f * RuleSeconds);
        Player.DashSeconds = 0.f;
        Player.bAdvancedByDash = false;
        if (Move.LengthSquared() > .025f)
        {
            Player.Facing = UnitDirection(Player.Facing.InterpolateTo(Move.Normalized(), Blend), Move);
        }
        Player.Sight = Player.Facing;
        Player.Velocity = Player.Velocity.InterpolateTo(Move * 5.f, Blend);
        Player.Position = Room.Walk(Player.Previous + Player.Velocity * RuleSeconds);
        Player.Velocity = (Player.Position - Player.Previous) / RuleSeconds;
        const float Depth = Room.ToLocal(Player.Position).Y;
        if (Depth < 2.9f)
        {
            LockerDoorUntil[Player.Team] = SimulationSeconds + .4f;
            if (Depth < -.12f) { Player.CrossLockerThreshold(false); }
        }
        return true;
    }
    const FPoint Local = Room.ToLocal(Player.Position);
    if (MatchBall.Carrier != Seat && std::abs(Local.X) < 1.86f && Local.Y > -2.9f && Local.Y < .5f)
    {
        LockerDoorUntil[Player.Team] = SimulationSeconds + .4f;
        if (Local.Y >= 0.f)
        {
            Player.CrossLockerThreshold(true);
            return true;
        }
    }
    if (Player.Health < FPersonalCapacity::MaximumHealth && FSportCourt::NearHomeStation(Player.Position, Player.Team))
    {
        Player.LastRecoveryStation = FSportCourt::NearestHomeStation(Player.Position, Player.Team);
        Player.LastRecoveryTime = SimulationSeconds;
        Player.RecoveryTick = TickNumber;
        Player.Health = FPersonalCapacity::MaximumHealth;
    }
    return false;
}


void FSportMatch::UpdateLeadingDefender()
{
    const auto Points = [this](int Seat) -> uint64_t {
        if (Seat < 0 || Seat == MatchBall.Carrier) { return 0; }
        const auto& Player = Players[Seat];
        if (Player.IsDown() || Player.bInLocker) { return 0; }
        return Player.Stats.Steals + 3ull * Player.Stats.Saves;
    };
    uint64_t Best = Points(DefensiveLeader);
    if (!Best) { DefensiveLeader = -1; }
    for (int Seat = 0; Seat < PlayerCount; ++Seat)
    {
        const uint64_t Score = Points(Seat);
        if (Score > Best)
        {
            DefensiveLeader = Seat;
            Best = Score;
        }
    }
}

void FSportMatch::ResolveContacts()
{
    for (int I=0; I<PlayerCount; ++I)
    {
        auto& P=Players[I];
        if (P.IsDown() || P.bInLocker || P.Cover >= 0 || P.DashSeconds > 0 || P.CentreJump.StepsLeft > 0)
        {
            continue;
        }
        for (int J=0; J<I; ++J)
        {
            auto& Q=Players[J];
            if (Q.IsDown() || Q.bInLocker || Q.Cover >= 0 || Q.DashSeconds > 0 || Q.CentreJump.StepsLeft > 0)
            {
                continue;
            }
            const auto Gap=P.Position-Q.Position;
            const float Distance=std::sqrt(Gap.LengthSquared());
            if (Distance>=.95f) { continue; }
            const auto Push=UnitDirection(Gap,{1,0})*((.95f-Distance)*.5f);
            P.Position=FSportCourt::Constrain(P.Position+Push,.49f);
            Q.Position=FSportCourt::Constrain(Q.Position-Push,.49f);
        }
    }
}

void FSportMatch::AddEffect(FPoint At, float Radius, FCourtEffect::EKind Kind, int Value, int Team)
{
    if (EffectCount < static_cast<int>(Effects.size()))
    {
        Effects[EffectCount++] = {At, Radius, TickNumber, Kind, static_cast<uint8_t>(Value), static_cast<int8_t>(Team), SimulationSeconds};
    }
}

void FSportMatch::Blast(FPoint At, float Radius, int Team, int CreditedSeat, int DirectPlayer, int DirectRobot, int ArtilleryPort)
{
    AddEffect(At, Radius, ArtilleryPort < 0 ? FCourtEffect::Blast : FCourtEffect::ArtilleryLanding, std::max(0, ArtilleryPort), Team);
    for (int I=0; I<PlayerCount; ++I)
    {
        auto& P=Players[I];
        const float D=std::sqrt((P.Position-At).LengthSquared());
        if (P.IsDown() || P.bInLocker || D>Radius || !FSportCourt::AcceptsBlast(P.Position)) { continue; }
        P.Knock(P.Position - At, (1.f - D / Radius) * 13.f + 4.f);
        if (I != DirectPlayer) { HitPlayer(I, P.Position, CreditedSeat); }
    }
    for (int I=0; Team>=0 && I<Robots.Count(); ++I)
    {
        const auto& Robot = Robots.Unit(I);
        if (I != DirectRobot && Robot.Health > 0 && !Robot.bWaitingForGate && !Robot.IsService() && (Robot.Position - At).LengthSquared() <= Radius * Radius &&
            FSportCourt::AcceptsBlast(Robot.Position)) { HitRobot(I, Robot.Position); }
    }
}

void FSportMatch::PreparePressure()
{
    Robots.PreparePressure();
    while (ShotCount < 510)
    {
        const int I = ShotCount;
        Fire({-28.f + (I % 47) * 1.2f, -16.f + (I % 35) * .9f}, {1.f, .2f}, -1, 2.3f);
    }
}

FBall FSportMatch::SampleLocalBall(float Fraction) const
{
    FBall Sample = MatchBall;
    if (LocalSteps && PreviousBall.Carrier == MatchBall.Carrier && bBallWasWaiting == WaitingForKickoff())
    {
        Sample.Position = PreviousBall.Position.InterpolateTo(MatchBall.Position, Fraction);
        Sample.Height = PreviousBall.Height + (MatchBall.Height - PreviousBall.Height) * Fraction;
        const float Turn = std::remainder(MatchBall.OrientationRadians - PreviousBall.OrientationRadians, 6.283185307f);
        Sample.OrientationRadians = PreviousBall.OrientationRadians + Turn * Fraction;
    }
    return Sample;
}

void FSportMatch::StepLocal(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats, IMatchPoseEvaluator* Poses)
{
    PreviousBall = MatchBall;
    bBallWasWaiting = WaitingForKickoff();
    const bool FirstHalf=(LocalSteps++ % 2)==0;
    if (FirstHalf) { ++TickNumber; }
    for (int I=0; I<PlayerCount; ++I)
    {
        Players[I].StartPose=FChallengerPose::Read(Players[I]);
        Players[I].bHasPosePair=true;
    }
    AdvanceRules(Input,HumanSeats,Poses);
}

void FSportMatch::Step(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats, IMatchPoseEvaluator* Poses)
{
    ++TickNumber;
    for (int I=0; I<PlayerCount; ++I) { Players[I].StartPose=FChallengerPose::Read(Players[I]); }
    AdvanceRules(Input,HumanSeats,Poses);
    for (int I=0; I<PlayerCount; ++I)
    {
        Players[I].HalfPose=FChallengerPose::Read(Players[I]);
        Players[I].bHasPosePair=true;
    }
    auto Continuous=Input;
    for (auto& Command : Continuous) { Command.Pressed=Command.Released=0; Command.FocusPressed=false; }
    AdvanceRules(Continuous,HumanSeats,Poses);
}

void FSportMatch::AdvanceRules(const std::array<FSeatCommand,MaxPlayers>& Input,uint8_t HumanSeats, IMatchPoseEvaluator* Poses)
{
    SimulationSeconds+=RuleSeconds;
    if (IsFinished()) { return; }
    ActivePoses = Poses;
    if (static_cast<int>(SimulationSeconds / 30.f) > OfferRevision)
    {
        ++OfferRevision;
        OfferTick = TickNumber;
        for (auto& Room : Rooms) { Room.Refresh(); }
    }
    for (int Team=0; Team<2; ++Team) { ReviewRoles(Team); }
    auto Commands = Input;
    for (int I = 0; I < PlayerCount; ++I)
    {
        if (!(HumanSeats & (1u << I))) { Commands[I] = BotCommand(I); }
    }
    for (int I=0; I<PlayerCount; ++I)
    {
        auto& Player = Players[I];
        auto& Command = Commands[I];
        if (!(Command.Held & Shot) && !(Command.Pressed & Shot)) { Player.bShopActionHeld = false; }
        if (Player.bInLocker && !Player.IsDown() && (Command.Pressed & Shot))
        {
            Rooms[Player.Team].Buy(I - TeamStart(Player.Team), Player.Position, Player.Facing, Player.Kit);
            Player.bShopActionHeld = true;
        }
        if (Player.bShopActionHeld)
        {
            Command.Pressed &= ~Shot;
            Command.Held &= ~Shot;
        }
        MovePlayer(I, Command, (HumanSeats & (1u << I)) != 0);
    }
    for (int I=EffectCount-1; I>=0; --I)
    {
        if (SimulationSeconds - Effects[I].BornSeconds >= Effects[I].Duration() + RuleSeconds) { Effects[I]=Effects[--EffectCount]; }
    }
    AdvanceWarnings();
    AdvanceEmitters();
    AdvanceShots();
    if (bFleetEnabled) { Robots.Step(*this); }
    if (WaitingForKickoff())
    {
        RestartRemaining -= RuleSeconds;
        if (RestartRemaining <= 0.f)
        {
            MatchBall = {};
            MatchBall.PickupTeam = RestartPickupTeam;
            MatchBall.PrioritySeconds = RestartPickupTeam >= 0 ? 4.5f : 0.f;
        }
    }
    else { AdvanceBall(Commands); }
    UpdateLeadingDefender();
    ResolveContacts();
    for (int I=0; I<PlayerCount; ++I)
    {
        EnforceGoalArea(I);
        EnforceRestartCircle(Players[I]);
        if (ReturnPropulsorSeats &&
            Players[I].Position.X * FSportCourt::ReturnPropulsorDirection(Players[I].Team) >= 0.f)
        {
            ReturnPropulsorSeats &= ~(1u << I);
        }
        Players[I].bThroughHeld = (Commands[I].Held & Through) != 0;
        Players[I].LastMove = Commands[I].Move;
    }
    Scoreboard.CompleteStep();
    if (Poses) { Poses->CompleteStep(*this); }
    ActivePoses = nullptr;
    if (IsFinished())
    {
        FinishedAtTick = TickNumber;
        RestartRemaining = 0.f;
        ReturnPropulsorSeats = 0;
        for (int I = 0; I < PlayerCount; ++I)
        {
            Players[I].CentreJump = {};
        }
    }
}
}
