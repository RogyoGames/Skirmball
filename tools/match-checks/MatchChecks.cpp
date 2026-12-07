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

int WriteMovementTrace(const char* InputFile, const char* OutputFile);

int main(int Argc, char** Argv)
{
    if (Argc == 4 && std::strcmp(Argv[1], "--movement-trace") == 0) { return WriteMovementTrace(Argv[2], Argv[3]); }
    if (Argc == 2 && std::strcmp(Argv[1], "--benchmark") == 0) { Measure(false); Measure(true); return 0; }
    CheckPersonalCapacities();
    int Hits = 0;
    for (int I = 0; I <= 300; ++I)
    {
        const float Distance = 1.f + static_cast<float>(I) * .01f;
        const bool Hit = CrossesDash(60, Distance);
        Require(Hit == CrossesDash(120, Distance), "Dash verdict differs by tick rate");
        Hits += Hit ? 1 : 0;
    }
    Require(Hits == 194, "Swept geometry differs from the original continuous reference");
    std::array<FSeatCommand, FSportMatch::MaxPlayers> Input {};
    FSportMatch Match;
    Input[0].Move = {7.36f, 2.6f};
    for (int I = 0; I < 140 && Match.Ball().Carrier < 0; ++I) { Match.Step(Input, 15); }
    Require(Match.Ball().Carrier == 0, "Kickoff pickup");
    Input[0] = {};
    Input[0].Pressed = Input[0].Released = Pass;
    Match.Step(Input, 15);
    Require(Match.Ball().Carrier == -1 && Match.Ball().Velocity.LengthSquared() > 0, "Short tap lost");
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
