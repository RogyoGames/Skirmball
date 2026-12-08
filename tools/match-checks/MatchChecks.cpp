#include "SportMatch.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>

using namespace Skirmball;

static void Require(bool Condition, const char* What)
{
    if (!Condition) { std::fprintf(stderr, "%s\n", What); std::exit(1); }
}

static bool CrossesDash(int Hz, float StartDistance)
{
    FPoint Projectile {-2.f, 0.f};
    FPoint Defender {0.f, -StartDistance};
    for (int I = 0; I < Hz * .3; ++I)
    {
        const FPoint NextProjectile = Projectile + FPoint{17.f / Hz, 0.f};
        const FPoint NextDefender = Defender + FPoint{0.f, 17.8f / Hz};
        float At;
        if (FirstContact(Projectile, NextProjectile, Defender, NextDefender, .67f, At)) { return true; }
        Projectile = NextProjectile;
        Defender = NextDefender;
    }
    return false;
}

static void CheckPersonalCapacities()
{
    std::array<FSeatCommand, FSportMatch::MaxPlayers> Commands {};
    FSportMatch Match(1);
    Match.EnableFleet(false);
    const auto& Body = Match.Player(0);
    Match.Fire(Body.Position, {}, 1, 2, 1.f);
    Commands[0].Pressed = CycleLeft;
    Match.Step(Commands, 3);
    Require(Body.Health == 4 && Body.Kit.Active() == ECapacity::Heal, "Healing setup");
    Commands[0].Pressed = 0;
    Commands[0].Held = Fire;
    Commands[0].Focus = 165;
    Match.Step(Commands, 3);
    Require(!Body.Personal.Healing && Body.Health == 4 && !Match.NumShots(), "Fire or sub-threshold focus activated healing");
    Commands[0].Focus = 166;
    Commands[0].FocusPressed = true;
    Match.Step(Commands, 3);
    Commands[0].FocusPressed = false;
    for (int I = 1; I < 140; ++I) { Match.Step(Commands, 3); }
    Require(Body.Personal.Healing && Body.Health == 4, "Healing toggled twice or healed too soon");
    for (int I = 0; I < 7; ++I) { Match.Step(Commands, 3); }
    Require(Body.Health == 5, "Healing did not restore one point");
    Commands[0].Focus = 0;
    Match.Step(Commands, 3);
    Commands[0].Focus = 0; // A complete tap between sends still reaches the referee.
    Commands[0].FocusPressed = true;
    Match.Step(Commands, 3);
    Require(!Body.Personal.Healing, "Second focus edge did not deactivate healing");

    FPersonalCapacity Personal;
    int Health = 6;
    Personal.Toggle(ECapacity::Shield);
    Personal.Toggle(ECapacity::Reflector);
    Require(Personal.Absorb(7) && !Personal.Reflector && Personal.Shield == 8, "Reflector priority");
    Require(Personal.Absorb(3) && Personal.Shield == 5 && Personal.Deflection == 1, "Shield absorption");
    Personal.Toggle(ECapacity::Boost);
    Personal.Advance(4.f, false, Health);
    Personal.Toggle(ECapacity::Boost);
    Require(Personal.BoostSeconds == 1.f && Personal.Deflection == 0.f, "Boost refresh or impact fade");
    Personal.Advance(12.f, false, Health);
    Require(!Personal.Shield && !Personal.BoostSeconds && !Personal.Absorb(1), "Capacity expiration");
}

static void CheckPreparation()
{
    FMatchPreparation Setup;
    auto& Kit = Setup.LocalKit(0);
    Require(Setup.TeamSize == 2 && !Setup.bTogether && Setup.LocalSeat(1)==2, "Starting team layout");
    Require(Kit.Credits()==12 && Kit.Slots()==3 && Kit.Item(0)==ECapacity::Rifle && Kit.Item(1)==ECapacity::Grenade && Kit.Item(2)==ECapacity::Heal, "Starting equipment");
    Require(Kit.ReplaceStarting(ECapacity::Sniper) && Kit.Credits()==11, "Starting trade-in");
    Require(Kit.ReplaceStarting(ECapacity::Heal) && Kit.Item(2)==ECapacity::Sniper && Kit.Credits()==11,"Swap owned equipment");
    Require(Kit.RemoveStartingSlot() && Kit.Credits()==14 && Kit.Slots()==2,"Remove and refund");
    Require(Kit.AddStartingSlot() && Kit.Active()==ECapacity::Pistol && Kit.Credits()==12,"Cheapest available slot");
    Setup.TeamSize=4;
    Require(Setup.LocalSeat(1)==4 && Setup.LocalKit(0).Active()==ECapacity::Pistol,"Preserve team kit on resize");
    Setup.bTogether=true;
    Require(Setup.LocalSeat(1)==1 && Setup.PlayableLocals(4)==4,"Shared team seats");
    Setup.TeamSize=2;
    Require(Setup.PlayableLocals(4)==2,"Shared team capacity");
    Setup.Fleet.Select(EFleetMode::Reinforced);
    Require(Setup.Fleet.Target(0)==10 && Setup.Fleet.Target(1)==14,"Reinforced draft");
    Setup.Fleet.Clear();
    Setup.Fleet.Edit(0,200);
    Setup.Fleet.Edit(7,9);
    Require(Setup.Fleet.Target(0)==64 && Setup.Fleet.Target(7)==8,"Fleet bounds");
    Setup.Fleet.Edit(0,2);
    Setup.Fleet.Select(EFleetMode::Standard);
    Setup.Fleet.Select(EFleetMode::Custom);
    Require(Setup.Fleet.Target(0)==2 && Setup.Fleet.Target(1)==0,"Retain custom draft");
    Setup.Levels.fill(EAiLevel::Inactive);
    FSportMatch Match(2);
    Match.ApplyPreparation(Setup);
    const auto Start = Match.Player(0).Position;
    for (int I=0; I<400; ++I) { Match.Step({},0); }
    Require(Match.Fleet().Count()==2 && Match.Fleet().Unit(1).Role==EFleetRole::Heavy,"Custom referee roster");
    Require(Match.Player(0).Position.X==Start.X && Match.Player(0).Position.Y==Start.Y && !Match.NumShots(),"Inactive AI");
    Require(Match.Player(0).Kit.Active()==ECapacity::Pistol,"Starting kit applied to referee");
    FSportMatch Fresh(2);
    Fresh.ApplyPreparation(Setup);
    Require(Fresh.Tick()==0 && Fresh.Score(0)==0 && Fresh.Ball().Carrier==-1 && Fresh.Player(0).Kit.Credits()==12,"Fresh round from saved preparation");
    FSportMatch Standard;
    for (int I=0; I<299; ++I) { Standard.Step({},15); }
    Require(!Standard.Fleet().Count(),"No automatic robot before five seconds");
    Standard.Step({},15);
    Require(Standard.Fleet().Count()==1,"First automatic dispatch");
    for (int I=0; I<359; ++I) { Standard.Step({},15); }
    Require(Standard.Fleet().Count()==1,"Standard dispatch cadence");
    Standard.Step({},15);
    Require(Standard.ElapsedSeconds() < 11.f && Standard.Fleet().Count()==1,"Reference clock before second dispatch");
    Standard.Step({},15);
    Require(Standard.ElapsedSeconds() >= 11.f && Standard.Fleet().Count()==2,"Second automatic dispatch");
}

static void CheckTeamPracticeTactics()
{
    std::array<FChallenger, 4> Players {};
    Players[0].Position = {0, 0};
    Players[1].Position = {6, 2};
    Players[2].Position = {1, -3};
    Players[3].Position = {-16, 5};
    Players[2].Team = Players[3].Team = 1;
    FBall Ball;
    Ball.Carrier = 0;
    FTeamTacticsView View{Players.data(), 2, 4, Ball, 1.f};
    FTeamRoles Roles;
    View.ReviewRoles(0, EAiLevel::High, Roles, FSportMatch::StepSeconds);
    Require(Roles.Presser == 0 && Roles.Keeper == 1, "The nearest player presses and another covers the goal");
    FBotDecision Carrier, Support;
    const auto PassCommand = View.ChooseCommand(0, EAiLevel::High, Roles, Carrier, ECapacity::Rifle, nullptr);
    Require((PassCommand.Pressed & Pass) != 0, "A pressured carrier uses the open passing lane");
    View.SimulationSeconds += .3f;
    const auto Release = View.ChooseCommand(0, EAiLevel::High, Roles, Carrier, ECapacity::Rifle, nullptr);
    Require((Release.Released & Pass) != 0, "The tactical pass releases as a seat input");
    Ball.Carrier = 2;
    const auto Defend = View.ChooseCommand(1, EAiLevel::High, Roles, Support, ECapacity::Rifle, nullptr);
    Require((Defend.Held & Through) != 0 && Defend.Move.X < 0.f, "The covering player retreats to defend");
}

static void CheckEndlessPractice()
{
    for (bool Endless : {false, true})
    {
        FSportMatch Match(2);
        Match.SetEndlessPractice(Endless);
        Match.EnableFleet(false);
        const int Goals = Endless ? 4 : 3;
        for (int Goal = 1; Goal <= Goals; ++Goal)
        {
            std::array<FSeatCommand, FSportMatch::MaxPlayers> Input {};
            Match.Transport(0, {0, 0}, true);
            Match.Step(Input, 15);
            Require(Match.Ball().Carrier == 0, "Training kickoff pickup");
            Match.Transport(0, {29.f, 0}, true);
            Input[0].Aim = {1, 0};
            Input[0].Pressed = Input[0].Held = Shot;
            Match.Step(Input, 15);
            Input[0].Pressed = 0;
            for (int I = 0; I < 26; ++I) { Match.Step(Input, 15); }
            Input[0].Held = 0;
            Input[0].Released = Shot;
            Match.Step(Input, 15);
            Input[0] = {};
            for (int I = 0; I < 90 && Match.Score(0) < Goal; ++I) { Match.Step(Input, 15); }
            Require(Match.Score(0) == Goal, "Practice score counts each goal exactly once");
            Require(Match.IsFinished() == (!Endless && Goal == 3), "Only a regulation match ends at three");
            if (!Match.IsFinished())
            {
                for (int I = 0; I < 210 && Match.WaitingForKickoff(); ++I) { Match.Step(Input, 15); }
                Require(!Match.WaitingForKickoff(), "Practice resumes on the same referee after a goal");
            }
        }
    }
}

static void CheckLocalPresentation()
{
    FSportMatch Match;
    Match.EnableFleet(false);
    const FPoint Start {0.f, 0.f};
    Match.Fire(Start, {12.f, 0.f}, 0, 1, 1.f);
    Match.Warn({0.f, 6.f}, .1f, FSportMatch::RuleSeconds, -1, 1);
    Match.StepLocal({}, 15);
    Require(Match.NumShots() == 1, "Local projectile remains in flight");
    const auto& Shot = Match.Projectile(0);
    const FPoint Middle = Shot.PreviousPosition.InterpolateTo(Shot.Position, .5f);
    Require(Shot.PreviousPosition.X == Start.X && std::abs(Middle.X - .05f) < .00001f, "Local projectile midpoint");
    Require(Match.NumEffects() == 1 && Match.Effect(0).Kind == 1, "Blast begins at detonation");
    const float Born = Match.Effect(0).BornSeconds;
    Require(Born > Shot.BornSeconds, "Projectile and blast carry their own event times");
    for (int I = 0; I < 83; ++I) { Match.StepLocal({}, 15); }
    Require(Match.NumEffects() == 1 && Match.Effect(0).BornSeconds == Born, "Blast retains its final authored frames");
    for (int I = 0; I < 4; ++I) { Match.StepLocal({}, 15); }
    Require(Match.NumEffects() == 0, "Blast expires after the interpolation interval");

    FSportMatch Stress(4);
    Stress.PreparePressure();
    for (int I = 0; I < Stress.Fleet().Count(); ++I)
    {
        const auto& Robot = Stress.Fleet().Unit(I);
        Require((Robot.PreviousPosition - Robot.Position).LengthSquared() == 0.f, "Pressure spawn has no phantom approach");
    }
}

static void Measure(bool Pressure)
{
    constexpr int Steps = 3600;
    FSportMatch Match(4);
    std::array<FSeatCommand, FSportMatch::MaxPlayers> Input {};
    std::vector<double> WallMicros;
    WallMicros.reserve(Steps);
    double CpuMicros = 0;
    int MinFleet = 9999, MinShots = 9999, MaxFleet = 0, MaxShots = 0;
    for (int I = 0; I < Steps; ++I)
    {
        if (Match.IsFinished()) { Match = FSportMatch(4); }
        if (Pressure) { Match.PreparePressure(); }
        const int Fleet = Match.Fleet().Count(), Shots = Match.NumShots();
        MinFleet = std::min(MinFleet, Fleet); MaxFleet = std::max(MaxFleet, Fleet);
        MinShots = std::min(MinShots, Shots); MaxShots = std::max(MaxShots, Shots);
        const auto Start = std::chrono::steady_clock::now();
        const auto CpuStart = std::clock();
        Match.Step(Input, 0);
        CpuMicros += (std::clock() - CpuStart) * (1.e6 / CLOCKS_PER_SEC);
        WallMicros.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count());
    }
    std::sort(WallMicros.begin(), WallMicros.end());
    std::printf("rules_only pressure=%d steps=%d fleet=%d..%d shots=%d..%d cpu_mean_us=%.2f wall_p50_us=%.2f wall_p99_us=%.2f wall_max_us=%.2f\n",
        Pressure, Steps, MinFleet, MaxFleet, MinShots, MaxShots, CpuMicros / Steps,
        WallMicros[Steps/2], WallMicros[Steps*99/100], WallMicros.back());
}

int WriteExhibitionTrace(int Steps, const char* Output);
int WriteActionTrace(const char* Cases, const char* Output);
int WriteBallTrace(const char* Cases, const char* Output);
int WriteMovementTrace(const char* InputFile, const char* OutputFile);

int main(int Argc, char** Argv)
{
    if (Argc == 4 && std::strcmp(Argv[1], "--exhibition") == 0) { return WriteExhibitionTrace(std::atoi(Argv[2]), Argv[3]); }
    if (Argc == 4 && std::strcmp(Argv[1], "--action-trace") == 0) { return WriteActionTrace(Argv[2], Argv[3]); }
    if (Argc == 4 && std::strcmp(Argv[1], "--ball-trace") == 0) { return WriteBallTrace(Argv[2], Argv[3]); }
    if (Argc == 4 && std::strcmp(Argv[1], "--movement-trace") == 0) { return WriteMovementTrace(Argv[2], Argv[3]); }
    if (Argc == 2 && std::strcmp(Argv[1], "--benchmark") == 0) { Measure(false); Measure(true); return 0; }
    CheckPersonalCapacities();
    CheckLocalPresentation();
    CheckEndlessPractice();
    CheckTeamPracticeTactics();
    int Hits = 0;
    for (int I = 0; I <= 300; ++I)
    {
        const float Distance = 1.f + static_cast<float>(I) * .01f;
        const bool Hit = CrossesDash(60, Distance);
        Require(Hit == CrossesDash(120, Distance), "Dash verdict differs by tick rate");
        Hits += Hit ? 1 : 0;
    }
    CheckPreparation();
    Require(Hits == 194, "Swept geometry differs from the original continuous reference");
    std::array<FSeatCommand, FSportMatch::MaxPlayers> Input {};
    FSportMatch Match;
    Input[0].Move = {7.36f, 2.6f};
    for (int I = 0; I < 140 && Match.Ball().Carrier < 0; ++I) { Match.Step(Input, 15); }
    Require(Match.Ball().Carrier == 0, "Kickoff pickup");
    Input[0] = {};
    Match.Transport(1, {-4.f, 2.f}, false);
    Input[0].Pressed = Input[0].Released = Pass;
    Match.Step(Input, 15);
    Require(Match.Ball().Carrier == 0, "Assisted pass bypassed the gather");
    Input[0] = {};
    for (int I=0; I<22 && Match.Ball().Carrier==0; ++I) { Match.Step(Input, 15); }
    Require(Match.Ball().Carrier == -1 && Match.Ball().Velocity.LengthSquared() > 0, "Buffered pass did not leave the palm");
    Input[0] = {};
    for (int I = 0; I < 120 && Match.Ball().Carrier < 0; ++I) { Match.Step(Input, 15); }
    Require(Match.Ball().Carrier == 1, "Assisted pass did not reach teammate");
    FSportMatch Eight(4);
    FSportMatch Replay(4);
    Input[1].Held = Fire;
    for (int I = 0; I < 3600; ++I)
    {
        Eight.Step(Input, 2);
        Replay.Step(Input, 2);
        Require(Eight.Score(0) == Replay.Score(0) && Eight.Ball().Position.X == Replay.Ball().Position.X
                && Eight.NumShots() == Replay.NumShots(), "Replay diverged");
    }
    std::printf("PASS: 301 sweeps, %d hits; between-send pass; catch; 3600-step 4v4 replay\n", Hits);
    return 0;
}
