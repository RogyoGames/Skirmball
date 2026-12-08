#include "SportMatch.h"
#include "SportCourt.h"
#include <limits>

namespace Skirmball
{
namespace
{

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

void FSportMatch::MovePlayer(int Index, const FSeatCommand& Command)
{
    auto& Player = Players[Index];
    const bool FireEdge = (Command.Held & EAction::Fire) && !Player.bFireHeld;
    Player.bFireHeld = (Command.Held & EAction::Fire) != 0;
    Player.WeaponAge += RuleSeconds;
    Player.GestureAge += RuleSeconds;
    Player.Previous = Player.Position;
    if (!Player.bInLocker) { Player.Personal.Advance(RuleSeconds, !Player.IsDown(), Player.Health); }
    Player.Focus = Command.Focus;
    if (Player.IsDown()) { return; }
    Player.RoomDelay = std::max(0.f, Player.RoomDelay - RuleSeconds);
    if (Command.Pressed & CycleLeft) { Player.Kit.Cycle(-1); }
    if (Command.Pressed & CycleRight) { Player.Kit.Cycle(1); }
    if (Player.bInLocker) { VisitLocker(Index, Command); return; }
    Player.bGuard = MatchBall.Carrier != Index && (Command.Held & Through) && (MatchBall.Thrower != Index || !MatchBall.bRequireRelease);
    const auto OriginalSight = Player.Sight;
    FSeatCommand Movement = Command;
    if (Player.bGuard)
    {
        Player.Lock = -1;
        Movement.Aim = MatchBall.Carrier >= 0 && Players[MatchBall.Carrier].Team != Player.Team
            ? UnitDirection(Players[MatchBall.Carrier].Position-Player.Position, OriginalSight) : OriginalSight;
    }
    else { AimAtOpponent(Index, Movement); }
    AdvanceMovementHalf(Player, Movement, MatchBall.Carrier == Index, Players.data(), PlayerCount);
    if (Player.bGuard && Player.Cover < 0) { Player.Sight = OriginalSight; }
    if (Player.ImpulseSeconds > 0)
    {
        Player.Position = FSportCourt::Constrain(Player.Position + Player.Impulse * RuleSeconds, .49f);
        Player.ImpulseSeconds -= RuleSeconds;
    }
    if (VisitLocker(Index, Command) || Player.bGuard) { return; }
    const auto Capacity = Player.Kit.Active();
    if (Command.FocusPressed) { Player.Personal.Toggle(Capacity); }
    if (Capacity == ECapacity::Turret || Capacity == ECapacity::Drone) { UseEmitter(Index, Command, FireEdge); return; }
    const bool IsGun = Capacity == ECapacity::Rifle || Capacity == ECapacity::Pistol ||
                       Capacity == ECapacity::Grenade || Capacity == ECapacity::Sniper;
    const float Cadence = Capacity==ECapacity::Rifle ? .14f : Capacity==ECapacity::Pistol ? .29f : .72f;
    if (IsGun && (Player.Cover < 0 || Player.bPeeking) && (Command.Held & EAction::Fire) && Player.WeaponAge >= Cadence && ShotCount < MaxShots)
    {
        Player.WeaponTick = TickNumber;
        const int Style = Capacity==ECapacity::Grenade ? 1 : Capacity==ECapacity::Sniper ? 2 : Capacity==ECapacity::Pistol ? 6 : 0;
        const float Speed = Style==1 ? 10.f : Style==2 ? 30.f : 17.f;
        const int Damage = Style==2 ? 3 : Style==6 ? 2 : 1;
        Fire(Player.Position+Player.Sight*.97f,Player.Sight*Speed,Player.Team,Damage,Style==1?.8f:1.5f,Style,Style==6?.13f:.19f);
        Player.WeaponAge = 0.f;
    }
}

void FSportMatch::AdvanceShots()
{
    for (int I = ShotCount - 1; I >= 0; --I)
    {
        auto& ShotState = Shots[I];
        ShotState.PreviousPosition = ShotState.Position;
        const FPoint End = ShotState.Position + ShotState.Velocity * RuleSeconds;
        float First = 2.f;
        const FPoint Clip=FSportCourt::Clip(End,.12f);
        const bool Stopped=ShotState.SecondsLeft<=RuleSeconds || FSportCourt::Blocked(ShotState.Position,End) || (Clip-End).LengthSquared()>0;
        int Hit = -1;
        for (int J = 0; J < PlayerCount; ++J)
        {
            const auto& Player = Players[J];
            float At;
            if (!Stopped && !Player.IsDown() && !Player.bInLocker && Player.Team != ShotState.Team &&
                FirstContact(ShotState.Position, End, Player.Position, Player.Position, .48f+ShotState.Radius, At) && At < First)
            {
                Hit = J;
                First = At;
            }
        }
        int RobotHit = -1;
        if (!Stopped && ShotState.Team >= 0)
        {
            for (int J = 0; J < Robots.Count(); ++J)
            {
                const auto& Robot = Robots.Unit(J);
                float At;
                if (Robot.Health > 0 && FirstContact(ShotState.Position, End, Robot.Position, Robot.Position, .66f+ShotState.Radius, At) && At < First)
                {
                    Hit = -1; RobotHit = J; First = At;
                }
            }
        }
        if (Hit >= 0)
        {
            const bool Reflected = Players[Hit].Personal.Reflector > 0;
            const int Before=Players[Hit].Health;
            DamagePlayer(Hit, ShotState.Damage);
            AddEffect(End,.72f,0,Before!=Players[Hit].Health ? ShotState.Damage : 0);
            if (Reflected)
            {
                ShotState.Team = Players[Hit].Team;
                ShotState.Velocity = ShotState.Velocity * -1.f;
                ShotState.SecondsLeft -= RuleSeconds;
                continue;
            }
        }
        if (RobotHit >= 0)
        {
            const int Before=Robots.Unit(RobotHit).Health;
            Robots.Hit(RobotHit, ShotState.Damage);
            AddEffect(End,.72f,0,Before!=Robots.Unit(RobotHit).Health ? ShotState.Damage : 0);
        }
        ShotState.Position = End;
        ShotState.SecondsLeft -= RuleSeconds;
        if (Hit >= 0 || RobotHit >= 0 || Stopped)
        {
            if (ShotState.Style==1) { Blast(End,3.8f,ShotState.Team); }
            Shots[I] = Shots[--ShotCount];
        }
    }
}

void FSportMatch::Fire(FPoint Start, FPoint Velocity, int Team, int Damage, float Life, int Style, float Radius)
{
    if (ShotCount < MaxShots) { Shots[ShotCount++] = {Start,Velocity,Team,Life,Damage,NextShotId++,TickNumber,static_cast<uint8_t>(Style),Radius,Start,SimulationSeconds}; }
}

void FSportMatch::Warn(FPoint At, float Radius, float Delay, int Team, int Damage)
{
    if (WarningCount < static_cast<int>(Warnings.size())) { Warnings[WarningCount++] = {At, Radius, Delay, Team, Damage, Delay}; }
}

void FSportMatch::DamagePlayer(int Seat, int Damage)
{
    auto& Player = Players[Seat];
    if (Player.IsDown() || Player.Personal.Absorb(Damage)) { return; }
    Player.Health = std::max(0, Player.Health - Damage);
    if (Player.IsDown()) { Player.Personal.Healing = false; Player.bGuard = false; Player.Cover = Player.Lock = -1; Player.bPeeking = false; }
    if (Player.IsDown() && MatchBall.Carrier == Seat)
    {
        MatchBall = {};
        MatchBall.Position = Player.BallCarryPosition();
        MatchBall.OrientationRadians = std::atan2(Player.Facing.Y, Player.Facing.X);
        MatchBall.Thrower = Seat;
        MatchBall.FlightAge = 0.f;
    }
}

void FSportMatch::PushPlayer(int Seat,FPoint Offset)
{
    auto& Player=Players[Seat];
    Player.Position=FSportCourt::Constrain(Player.Position+Offset,.49f);
}

void FSportMatch::Transport(int Seat, FPoint Position, bool bArrived)
{
    auto& Player = Players[Seat];
    Player.Place(Position);
    if (bArrived)
    {
        Player.bTransported = false;
        Player.Health = 6;
        Player.Personal.Recover();
        Player.ImpulseSeconds = 0;
        Player.LastMove = {};
    }
}

void FSportMatch::RideAmbulance(int Seat, FPoint Position, float Progress)
{
    auto& Patient = Players[Seat];
    Patient.bTransported = true;
    Patient.Health = std::max(Patient.Health, std::clamp(static_cast<int>(Progress*6.f), 0, 5));
    Transport(Seat, Position, false);
}

void FSportMatch::AdvanceWarnings()
{
    for (int I = WarningCount - 1; I >= 0; --I)
    {
        auto& Warning = Warnings[I];
        Warning.Delay -= RuleSeconds;
        if (Warning.Delay > 0.f) { continue; }
        Blast(Warning.Center,Warning.Radius,Warning.Team);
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
    const FPoint Door = FSportCourt::Gate(4 + Player.Team);
    const FPoint Inward = FSportCourt::Inward(4 + Player.Team);
    if (Player.bInLocker)
    {
        Player.Place(Room.Walk(Player.Position + Command.Move.Limited() * (5.f * RuleSeconds)));
        if (Command.Pressed & Pass) { Room.Buy(Seat - TeamStart(Player.Team), Player.Position, Player.Kit); }
        if (Player.RoomDelay <= 0.f && std::abs(Player.Position.X) < 1.3f &&
            Player.Position.Y < -.5f * Room.Height() + .85f && Command.Move.Y < -.2f)
        {
            Player.bInLocker = false;
            LockerDoorUntil[Player.Team] = SimulationSeconds + .65f;
            Player.Place(Door + Inward * 3.1f);
            Player.bGuard = false;
            Player.Lock = -1;
            Player.RoomDelay = .6f;
        }
        return true;
    }
    if (FSportCourt::NearHomeStation(Player.Position, Player.Team))
    {
        Player.StationSeconds += RuleSeconds;
        if (Player.StationSeconds >= 1.f)
        {
            Player.Health = std::min(6, Player.Health+1);
            Player.StationSeconds -= 1.f;
        }
    }
    else { Player.StationSeconds = 0; }
    const FPoint Delta = Player.Position - Door;
    const float Normal = Delta.Dot(Inward);
    const float Tangent = Delta.Dot({-Inward.Y, Inward.X});
    const bool Eligible = MatchBall.Carrier != Seat && std::abs(Tangent) < 1.85f && Normal >= 0.f && Normal < 2.9f;
    if (Eligible) { LockerDoorUntil[Player.Team] = SimulationSeconds + .4f; }
    if (Eligible && Player.RoomDelay <= 0.f &&
        ((Command.Pressed & Pass) || (Normal < 1.6f && Command.Move.Dot(Inward) < -.2f)))
    {
        Player.bInLocker = true;
        Player.Place({0, -.5f * Room.Height() + 1.6f});
        Player.bGuard = false;
        Player.Lock = -1;
        Player.RoomDelay = .55f;
        return true;
    }
    return false;
}


void FSportMatch::ResolveContacts()
{
    for (int I=0; I<PlayerCount; ++I)
    {
        auto& P=Players[I];
        if (P.IsDown() || P.bInLocker || P.Cover>=0 || P.DashSeconds>0) { continue; }
        for (int J=0; J<I; ++J)
        {
            auto& Q=Players[J];
            if (Q.IsDown() || Q.bInLocker || Q.Cover>=0 || Q.DashSeconds>0) { continue; }
            const auto Gap=P.Position-Q.Position;
            const float Distance=std::sqrt(Gap.LengthSquared());
            if (Distance>=.95f) { continue; }
            const auto Push=UnitDirection(Gap,{1,0})*((.95f-Distance)*.5f);
            P.Position=FSportCourt::Constrain(P.Position+Push,.49f);
            Q.Position=FSportCourt::Constrain(Q.Position-Push,.49f);
        }
    }
}

void FSportMatch::AimAtOpponent(int Seat,FSeatCommand& Command)
{
    auto& P=Players[Seat];
    const bool Flick=std::abs(Command.Aim.X)>.68f;
    const int Change=Flick && !P.bAimFlick ? (Command.Aim.X>0 ? 1 : -1) : 0;
    P.bAimFlick=Flick;
    if (Command.Focus<248) { P.Lock=-1; return; }
    if (P.Lock<0 && Command.Aim.LengthSquared()>.025f) { P.Sight=UnitDirection(Command.Aim,P.Sight); }
    const auto Capacity=P.Kit.Active();
    const float Range=Capacity==ECapacity::Sniper ? 26.f : Capacity==ECapacity::Pistol ? 13.f : 18.f;
    float Best=std::numeric_limits<float>::max();
    int Chosen=-1;
    FPoint Aim=P.Sight;
    const auto Consider=[&](int Id,FPoint Target)
    {
        const auto Delta=Target-P.Position;
        const float D=std::sqrt(Delta.LengthSquared());
        if (D<.01f || D>Range) { return; }
        const auto Axis=Delta*(1.f/D);
        const float Dot=Axis.Dot(P.Sight), Side=Axis.Dot({P.Sight.Y,-P.Sight.X});
        if ((Id!=P.Lock && Dot<(Change ? .15f : .77f)) || FSportCourt::Blocked(P.Position,Target)) { return; }
        const float Rank=Id==P.Lock ? (Change?4.f:-1.f) : 1.f-Dot+D*.008f+(Change && ((Side>0)-(Side<0))!=Change ? 2.f:0.f);
        if (Rank<Best) { Best=Rank; Chosen=Id; Aim=Axis; }
    };
    for (int I=0; I<PlayerCount; ++I)
    {
        const auto& Q=Players[I];
        if (Q.Team!=P.Team && !Q.IsDown() && !Q.bInLocker) { Consider(I,Q.Position); }
    }
    for (int I=0; I<Robots.Count(); ++I)
    {
        const auto& Unit=Robots.Unit(I);
        if (Unit.Health && Unit.Role!=EFleetRole::Ambulance && Unit.Role!=EFleetRole::Cleaner) { Consider(Unit.Id,Unit.Position); }
    }
    P.Lock=Chosen;
    Command.Aim=Aim;
}

void FSportMatch::AddEffect(FPoint At,float Radius,int Kind,int Value)
{
    if (EffectCount < static_cast<int>(Effects.size())) { Effects[EffectCount++]={At,Radius,TickNumber,static_cast<uint8_t>(Kind),static_cast<uint8_t>(Value),SimulationSeconds}; }
}

void FSportMatch::Blast(FPoint At,float Radius,int Team)
{
    AddEffect(At,Radius,1,0);
    for (int I=0; I<PlayerCount; ++I)
    {
        auto& P=Players[I];
        const float D=std::sqrt((P.Position-At).LengthSquared());
        if (P.IsDown() || P.bInLocker || P.Team==Team || D>Radius) { continue; }
        P.Impulse=UnitDirection(P.Position-At,P.Sight)*((1.f-D/Radius)*13.f+4.f);
        P.ImpulseSeconds=.19f;
        const int Before=P.Health;
        DamagePlayer(I,2);
        AddEffect(P.Position,.72f,0,Before!=P.Health ? 2 : 0);
    }
    for (int I=0; Team>=0 && I<Robots.Count(); ++I)
    {
        if ((Robots.Unit(I).Position-At).LengthSquared()<=Radius*Radius) { Robots.Hit(I,3); }
    }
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

void FSportMatch::StepLocal(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats)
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
    AdvanceRules(Input,HumanSeats);
}

void FSportMatch::Step(const std::array<FSeatCommand, MaxPlayers>& Input, uint8_t HumanSeats)
{
    ++TickNumber;
    for (int I=0; I<PlayerCount; ++I) { Players[I].StartPose=FChallengerPose::Read(Players[I]); }
    AdvanceRules(Input,HumanSeats);
    for (int I=0; I<PlayerCount; ++I)
    {
        Players[I].HalfPose=FChallengerPose::Read(Players[I]);
        Players[I].bHasPosePair=true;
    }
    auto Continuous=Input;
    for (auto& Command : Continuous) { Command.Pressed=Command.Released=0; Command.FocusPressed=false; }
    AdvanceRules(Continuous,HumanSeats);
}

void FSportMatch::AdvanceRules(const std::array<FSeatCommand,MaxPlayers>& Input,uint8_t HumanSeats)
{
    SimulationSeconds+=RuleSeconds;
    if (IsFinished()) { return; }
    if (static_cast<int>(SimulationSeconds / 30.f) > OfferRevision)
    {
        ++OfferRevision;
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
        MovePlayer(I, Commands[I]);
    }
    for (int I=EffectCount-1; I>=0; --I)
    {
        if (SimulationSeconds - Effects[I].BornSeconds >= (Effects[I].Kind ? .7f : .52f) + RuleSeconds) { Effects[I]=Effects[--EffectCount]; }
    }
    AdvanceWarnings();
    AdvanceEmitters();
    AdvanceShots();
    if (bFleetEnabled) { Robots.Step(*this); }
    if (WaitingForKickoff())
    {
        RestartRemaining -= RuleSeconds;
        if (RestartRemaining <= 0.f) { MatchBall = {}; }
    }
    else { AdvanceBall(Commands); }
    ResolveContacts();
    for (int I=0; I<PlayerCount; ++I)
    {
        Players[I].bThroughHeld = (Commands[I].Held & Through) != 0;
        Players[I].LastMove = Commands[I].Move;
    }
}
}
