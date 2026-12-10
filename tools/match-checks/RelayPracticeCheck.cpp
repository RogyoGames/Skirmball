#include "SportMatch.h"
#include "../../unreal/Source/Skirmball/Private/Network/RelayPractice.h"
#include "../../unreal/Source/Skirmball/Private/Network/RecoveryPractice.h"
#include <iostream>

namespace
{
Skirmball::FPracticeCourtView Observe(const Skirmball::FSportMatch& Match, int Tick)
{
    using namespace Skirmball;
    const auto& Ball = Match.Ball();
    FPracticeCourtView View;
    View.Tick = Tick;
    View.GoalTick = Match.GoalTick();
    View.Carrier = Ball.Carrier;
    View.RestartTeam = Match.WaitingForKickoff() ? Match.RestartTeam() : Ball.PickupTeam;
    View.Ball = Ball.Position;
    for (int I = 0; I < 8; ++I)
    {
        View.Positions[I] = Match.Player(I).Position;
        View.Velocities[I] = Match.Player(I).Velocity;
        View.Active[I] = !Match.Player(I).IsDown();
    }
    return View;
}
}

int CheckRelayPractice()
{
    using namespace Skirmball;
    FSportMatch Match(4);
    Match.EnableFleet(false);
    std::array<FRelayPractice, 8> Clients {};
    int PreviousCarrier = -1;
    int PreviousFlight = 0;
    FPoint PreviousBall;
    bool Credited = false, ReleasedThrough = false, Received = false, Relayed = false, Finished = false;
    for (int Tick = 1; Tick <= 5400; ++Tick)
    {
        const auto& Ball = Match.Ball();
        auto View = Observe(Match, Tick);
        if (Tick > 1 && View.Carrier < 0 && PreviousCarrier < 0 && PreviousFlight == Ball.FlightKind && !Match.WaitingForKickoff())
        {
            View.BallVelocity = (View.Ball - PreviousBall) * 60.f;
        }
        PreviousBall = View.Ball;
        PreviousFlight = Ball.FlightKind;
        std::array<FSeatCommand, 8> Inputs {};
        for (int I = 0; I < 8; ++I)
        {
            View.Receiver = Match.Player(I).Receiver;
            if (View.Active[I]) { Inputs[I] = Clients[I].Choose(View, I); }
        }
        Match.Step(Inputs, 255);
        Credited |= Match.Player(0).Stats.OpponentsKnockedOut && Match.Player(4).IsDown();
        ReleasedThrough |= Credited && PreviousCarrier == 0 && Ball.Thrower == 0 && Ball.FlightKind == Through;
        Received |= ReleasedThrough && Ball.Carrier == 1;
        Relayed |= Received && PreviousCarrier == 1 && Ball.Thrower == 1 && Ball.FlightKind == Pass;
        Finished |= Relayed && Ball.Carrier == 2;
        if (PreviousCarrier != Ball.Carrier || Tick % 300 == 0)
        {
            std::cout << Tick << " carrier=" << Ball.Carrier << " flight=" << int(Ball.FlightKind)
                << " defender_hp=" << Match.Player(4).Health << " relay=" << Credited << ReleasedThrough << Received << Relayed << Finished;
            for (int I : {0, 1, 2, 4}) { const auto P = Match.Player(I).Position; std::cout << " " << I << "=" << P.X << "," << P.Y; }
            std::cout << '\n';
        }
        if (Match.Score(0) || Match.Score(1))
        {
            std::cout << "goal tick " << Tick << " finisher " << Match.GoalFinisher() << '\n';
            return Finished && Match.GoalFinisher() == 2 ? 0 : 1;
        }
        PreviousCarrier = Ball.Carrier;
    }
    return 1;
}

int CheckRecoveryPractice()
{
    using namespace Skirmball;
    FSportMatch Match(4);
    Match.EnableFleet(false);
    std::array<FRecoveryPractice, 8> Clients {};
    int LastStealTick = 0, LastWinner = -1, LastVictim = -1;
    for (int Tick = 1; Tick <= 1800; ++Tick)
    {
        const auto View = Observe(Match, Tick);
        const int Former = View.Carrier;
        std::array<FSeatCommand, 8> Inputs {};
        std::array<int, 8> PreviousSteals {};
        for (int I = 0; I < 8; ++I)
        {
            PreviousSteals[I] = Match.Player(I).Stats.Steals;
            if (View.Active[I]) { Inputs[I] = Clients[I].Choose(View, I); }
        }
        Match.Step(Inputs, 255);
        const int Winner = Match.Ball().Carrier;
        if (Former < 0 || Winner < 0 || Former == Winner) { continue; }
        const auto& Player = Match.Player(Winner);
        if (Player.Stats.Steals <= PreviousSteals[Winner] || !(Player.DashContacts & (1u << Former))) { continue; }
        std::cout << "Dash steal at tick " << Tick << " by " << Winner << " from " << Former << '\n';
        if (Winner == LastVictim && Former == LastWinner && Tick - LastStealTick <= 180) { return 0; }
        LastWinner = Winner;
        LastVictim = Former;
        LastStealTick = Tick;
    }
    return 1;
}
