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
