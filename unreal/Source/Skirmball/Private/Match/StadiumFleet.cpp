#include "StadiumFleet.h"
#include "SportMatch.h"
#include "SportCourt.h"

namespace Skirmball
{
namespace
{
constexpr EFleetRole Order[] = {EFleetRole::Rapid, EFleetRole::Heavy, EFleetRole::Diffuser, EFleetRole::Barricade,
    EFleetRole::Artillery, EFleetRole::Epicentre, EFleetRole::Carrier};
constexpr int GateOrder[] = {1, 3, 0, 2};

FPoint FleetDirection(FPoint Delta, FPoint Fallback)
{
    const float Distance = std::sqrt(Delta.LengthSquared());
    return Distance > .0001f ? Delta * (1.f / Distance) : Fallback;
}

void Move(FAutomaton& Bot, FPoint Target, float Speed, bool bFlying = false)
{
    const FPoint Delta = Target - Bot.Position;
    if (Delta.LengthSquared()<.0001f) { return; }
    const FPoint Desired=FleetDirection(Delta,Bot.Heading);
    Bot.Heading=FleetDirection(Bot.Heading+(Desired-Bot.Heading)*(FSportMatch::RuleSeconds*8.f),Bot.Heading);
    const FPoint Next = Bot.Position + Delta.Limited(Speed * FSportMatch::RuleSeconds);
    Bot.Position = bFlying ? Next : FSportCourt::Constrain(Next, .57f);
}
}

void FStadiumFleet::Spawn(EFleetRole Role,int Passenger)
{
    const int Gate=GateOrder[NextGate++ % 4];
    GateUntil[Gate] = Time + 2.6f;
    const auto Inward=FSportCourt::Inward(Gate);
    SpawnAt(Role,Passenger,Gate,FSportCourt::Gate(Gate)+Inward*.85f,Inward);
}

void FStadiumFleet::SpawnAt(EFleetRole Role,int Passenger,int Gate,FPoint Position,FPoint Heading)
{
    if (Used == Capacity) { return; }
    auto& Bot = Units[Used++];
    Bot = {};
    Bot.Id = NextId++;
    Bot.Role = Role;
    ++Present[static_cast<int>(Role)];
    Bot.Passenger = Passenger;
    Bot.Gate=Gate;
    Bot.PreviousPosition = Bot.Position = Position;
    Bot.PreviousHeading = Bot.Heading = Heading;
    Bot.Health = Role == EFleetRole::Heavy ? 10 : Role == EFleetRole::Barricade ? 8 : 4;
}

void FStadiumFleet::Hit(int Index, int Damage)
{
    auto& Bot = Units[Index];
    if (Bot.Role != EFleetRole::Ambulance && Bot.Role != EFleetRole::Cleaner)
    {
        Bot.Health = std::max(0, Bot.Health - Damage);
    }
}

void FStadiumFleet::PreparePressure()
{
    while (Used < 100)
    {
        Spawn(Order[Dispatch++ % 7]);
        const int I = Used - 1;
        Units[I].PreviousPosition = Units[I].Position = {-26.f + (I % 14) * 4.f, -14.f + (I / 14) * 4.f};
    }
}

void FStadiumFleet::Step(FSportMatch& Match)
{
    Time = Match.ElapsedSeconds();
    for (int I = Used - 1; I >= 0; --I)
    {
        if (Units[I].Health > 0) { continue; }
        if (Units[I].Role!=EFleetRole::Ambulance && Units[I].Role!=EFleetRole::Cleaner && !Units[I].bReturning && WreckCount < Capacity) { Wrecks[WreckCount++] = Units[I].Position; }
        --Present[static_cast<int>(Units[I].Role)];
        std::move(Units.begin()+I+1, Units.begin()+Used, Units.begin()+I);
        --Used;
    }
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        if (!Match.Player(I).IsDown()) { continue; }
        bool bAssigned = false;
        for (int J = 0; J < Used; ++J) { bAssigned |= Units[J].Passenger == I; }
        if (bAssigned) { continue; }
        const int Limit = Composition.Mode() == EFleetMode::Custom ? Composition.Target(8) : 8;
        if (Limit == 0)
        {
            const auto& Player = Match.Player(I);
            Match.Transport(I, {Player.Team == 0 ? -35.4f : 35.4f, Player.Position.Y >= 0.f ? 5.f : -5.f}, true);
        }
        else if (Present[8] < Limit) { Spawn(EFleetRole::Ambulance, I); }
    }
    if (Match.ElapsedSeconds() >= NextDispatchSeconds) { DispatchWave(Match.ElapsedSeconds()); }
    const int CleanerLimit = Composition.Mode() == EFleetMode::Custom ? Composition.Target(7) : 1;
    if (Present[7] < std::min(WreckCount / 4, CleanerLimit)) { Spawn(EFleetRole::Cleaner); }
    const int CountBeforeDispatch = Used;
    for (int I = 0; I < CountBeforeDispatch; ++I) { Advance(Match, Units[I]); }
}

void FStadiumFleet::Configure(const FFleetComposition& Setup, EAiLevel Difficulty)
{
    Composition = Setup;
    Level = Difficulty;
    NextDispatchSeconds = Composition.Mode() == EFleetMode::Custom ? 0.f : 5.f;
}

void FStadiumFleet::DispatchWave(float MatchTime)
{
    if (Composition.Mode() != EFleetMode::Custom)
    {
        const bool Reinforced = Composition.Mode() == EFleetMode::Reinforced;
        const int Number = std::min((Reinforced ? 64 : 12) - Used, Reinforced ? 4 : 1);
        for (int I = 0; I < Number; ++I) { Spawn(Order[Dispatch++ % 7]); }
        if (Number > 0) { NextDispatchSeconds = Reinforced ? MatchTime + 1.8f : NextDispatchSeconds + 6.f; }
        return;
    }
    for (int Added = 0, Full = 0; Added < 4 && Full < 7 && Used < Capacity;)
    {
        const auto Role = Order[Dispatch++ % 7];
        const int Index = static_cast<int>(Role);
        const int Missing = Composition.Target(Index) - Present[Index];
        const bool ViaCarrier = Role == EFleetRole::Rapid && Composition.Target(6) > 0 && Missing <= 4;
        if (Missing <= 0 || ViaCarrier) { ++Full; continue; }
        Spawn(Role);
        ++Added;
        Full = 0;
    }
    NextDispatchSeconds = MatchTime + .65f;
}

void FStadiumFleet::Advance(FSportMatch& Match, FAutomaton& Bot)
{
    Bot.PreviousPosition = Bot.Position;
    Bot.PreviousHeading = Bot.Heading;
    Bot.Age += FSportMatch::RuleSeconds;
    Bot.ActionAge += FSportMatch::RuleSeconds;
    const FPoint Gate = FSportCourt::Gate(Bot.Gate);
    if (Bot.Role == EFleetRole::Ambulance)
    {
        const auto& Patient = Match.Player(Bot.Passenger);
        if (!Patient.IsDown()) { Bot.Health=0; return; }
        const FPoint Home {Patient.Team == 0 ? -35.4f : 35.4f, Patient.Position.Y>=0 ? 5.f : -5.f};
        Move(Bot, Bot.bReturning ? Home : Patient.Position, Bot.bReturning ? 11.f : 13.f, true);
        if (Bot.bReturning)
        {
            const bool bArrived = (Home - Bot.Position).LengthSquared() < .42f;
            const float Distance = std::sqrt((Home - Bot.Position).LengthSquared());
            Match.RideAmbulance(Bot.Passenger, Bot.Position, 1.f - Distance / Bot.ReturnDistance);
            if (bArrived) { Match.Transport(Bot.Passenger, Home, true); Bot.Health = 0; }
        }
        else if ((Patient.Position - Bot.Position).LengthSquared() < .42f)
        {
            Bot.ReturnDistance = std::max(.01f, std::sqrt((Home - Bot.Position).LengthSquared()));
            Bot.bReturning = true;
        }
        return;
    }
    if (Bot.Role == EFleetRole::Cleaner)
    {
        const FPoint Target = WreckCount > 0 ? Wrecks[0] : Gate;
        Move(Bot, Target, 4.7f, true);
        if ((Target - Bot.Position).LengthSquared() < .3f)
        {
            if (WreckCount > 0) { std::move(Wrecks.begin()+1,Wrecks.begin()+WreckCount,Wrecks.begin()); --WreckCount; }
            else { Bot.bReturning = true; Bot.Health = 0; }
        }
        return;
    }
    if (Bot.Age < 1.6f) { Move(Bot, Gate + FSportCourt::Inward(Bot.Gate)*6.f, 3.f); return; }
    if (Bot.Role == EFleetRole::Carrier)
    {
        if (!Bot.bReturning && Bot.Age > 3.f)
        {
            const int Drops = Composition.Mode() == EFleetMode::Custom ? std::min(4, Composition.Target(1) - Present[1]) : 4;
            for (int I = 0; I < Drops && Used < Capacity; ++I)
            {
                SpawnAt(EFleetRole::Rapid,-1,Bot.Gate,Bot.Position + FPoint{(I % 2 - .5f) * 1.6f, (I / 2 - .5f) * 1.8f},Bot.Heading);
            }
            Bot.bReturning = true;
        }
        if (Bot.bReturning)
        {
            GateUntil[Bot.Gate] = Time + 1.f;
            Move(Bot, Gate, 6.f, true);
            if ((Bot.Position - Gate).LengthSquared() < .16f) { Bot.Health = 0; }
        }
        return;
    }
    if (Level == EAiLevel::Inactive) { return; }
    float Best = 1.e15f;
    int Seat = -1;
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        const auto& Player = Match.Player(I);
        const float Dist = (Player.Position - Bot.Position).LengthSquared();
        if (!Player.IsDown() && !Player.bInLocker && Dist < Best) { Best = Dist; Seat = I; }
    }
    if (Seat < 0) { return; }
    const FPoint Target = Match.Player(Seat).Position;
    const auto Intercept=Level==EAiLevel::High ? Target+Match.Player(Seat).Velocity*.24f : Target;
    const float IntervalScale=Level==EAiLevel::Low ? 1.8f : Level==EAiLevel::High ? .72f : 1.f;
    if (Bot.Role==EFleetRole::Epicentre)
    {
        if (Best>9.f) { Move(Bot,Intercept,2.1f); }
        if (Best<5.6f*5.6f && Bot.ActionAge>3.1f*IntervalScale)
        {
            Bot.Heading=FleetDirection(Target-Bot.Position,Bot.Heading);
            Bot.ActionAge = 0.f;
            Match.Warn(Bot.Position,5.2f,.7f,-1,3);
        }
        return;
    }
    const float Reach = Bot.Role == EFleetRole::Artillery ? 21.f : Bot.Role == EFleetRole::Rapid ? 7.f : 10.f;
    if (Bot.Role == EFleetRole::Barricade)
    {
        if (Best > 25.f && Bot.Age < 8.f) { Move(Bot, Intercept, 1.9f); }
        for (int I=0; I<Match.NumPlayers(); ++I)
        {
            const auto& P=Match.Player(I);
            const auto Gap=P.Position-Bot.Position;
            if (!P.IsDown() && !P.bInLocker && Gap.LengthSquared()<1.9f) { Match.PushPlayer(I,FleetDirection(Gap,Bot.Heading)*(5.f*FSportMatch::RuleSeconds)); }
        }
        return;
    }
    if (Best > Reach * Reach * .78f * .78f) { Move(Bot, Intercept, Bot.Role == EFleetRole::Rapid ? 4.3f : 1.75f); }
    if (Best > Reach * Reach || Bot.ActionAge < (Bot.Role==EFleetRole::Rapid ? 1.5f : 2.55f)*IntervalScale) { return; }
    ++Bot.AttackCount;
    Bot.ActionAge = 0.f;
    Bot.Heading = FleetDirection(Intercept - Bot.Position, Bot.Heading);
    if (Bot.Role == EFleetRole::Diffuser)
    {
        for (int I = 0; I < 9; ++I)
        {
            const float Angle = I * 6.2831853f / 9.f + Bot.Age * .18f;
            Match.Fire(Bot.Position, FPoint{std::cos(Angle), std::sin(Angle)} * 5.2f, -1, 1, 2.3f, 4, .23f);
        }
    }
    else if (Bot.Role == EFleetRole::Artillery)
    {
        const float Lead = Level == EAiLevel::Low ? 0.f : Level == EAiLevel::High ? .48f : .18f;
        Match.Warn(Target + Match.Player(Seat).Velocity * Lead,2.2f,.75f,-1,2);
    }
    else { Match.Fire(Bot.Position, Bot.Heading * (Bot.Role == EFleetRole::Heavy ? 6.2f : 8.f),
                      -1, Bot.Role == EFleetRole::Heavy ? 2 : 1, 2.3f, 3, Bot.Role == EFleetRole::Heavy ? .26f : .16f); }
}
}
