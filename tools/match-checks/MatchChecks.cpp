#include "SportMatch.h"
#include "SportCourt.h"
#include "RulePoseReplay.h"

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

static void CheckPoseGeometry()
{
    FSportMatch Match(1);
    Match.EnableFleet(false);
    Match.Transport(0, {}, false);
    Match.StepLocal({}, 3);
    const auto& Player = Match.Player(0);
    Require(Match.Ball().Carrier == 0, "Socket fixture failed to gather");
    const auto Near = [](FPoint A, FPoint B) { return (A - B).LengthSquared() < .000001f; };
    const float Now = Match.ElapsedSeconds();
    const FChallengerSockets Pose{{-.41f, .52f}, {.77f, .36f}, {0, 1}, Now, int(Player.Kit.Active())};
    Match.CompleteChallengerPose(0, Pose);
    auto Stale = Pose;
    Stale.Carry = {};
    Stale.Seconds = Now - .01f;
    Match.CompleteChallengerPose(0, Stale);
    Stale.Seconds = Now + .01f;
    Match.CompleteChallengerPose(0, Stale);
    Require(Near(Player.BallCarryPosition(Now + .074f), Player.Position + Pose.Carry), "Fresh carry anchor changed");
    Require(!Near(Player.BallCarryPosition(Now + .076f), Player.Position + Pose.Carry), "Expired carry anchor used");
    Require(Near(Player.DeploymentHand(Now + .099f), Player.Position + Pose.Outlet), "Fresh deployment outlet changed");
    Require(!Player.HasOutlet(Now + .101f), "Expired weapon outlet used");

    auto Commands = std::array<FSeatCommand, FSportMatch::MaxPlayers>{};
    Commands[0].Held = Fire;
    Match.StepLocal(Commands, 3);
    Require(Match.NumShots() && Near(Match.Projectile(0).PreviousPosition, Pose.Outlet), "Shot missed the completed barrel");
    Require(Near(Match.Ball().Position, Player.Position + Pose.Carry), "Carrier missed the completed hand");
    Match.CompleteChallengerPose(0, {Pose.Carry, {}, {}, Match.ElapsedSeconds(), -1});
    Require(!Player.HasOutlet(Match.ElapsedSeconds()), "Stowed weapon supplied an outlet");
    const auto BeforeKnockout = Player.Position + Pose.Carry;
    const auto DropVelocity = Player.Velocity * .32f - FPoint{Player.Facing.Y, -Player.Facing.X} * 4.7f;
    // Each projectile hits the stationary carrier during the same rule step, before the next carry sample.
    for (int I = 0; I < FPersonalCapacity::MaximumHealth / 15 + 1; ++I) { Match.Fire(Player.Position, {}, 1, 1.f); }
    Match.StepLocal({}, 3);
    Require(Player.IsDown() && Match.Ball().Carrier < 0 && Match.Ball().Thrower == 0, "Carrier did not drop on KO");
    Require(Near(Match.Ball().Position, BeforeKnockout + DropVelocity * FSportMatch::RuleSeconds),
            "KO ball did not leave the completed hand");
}

static void CheckPersonalCapacities()
{
    std::array<FSeatCommand, FSportMatch::MaxPlayers> Commands {};
    FSportMatch Match(1);
    Match.EnableFleet(false);
    const auto& Body = Match.Player(0);
    Match.Fire(Body.Position, {}, 1, 1.f);
    Commands[0].Pressed = CycleLeft;
    Match.Step(Commands, 3);
    const int Wounded = Body.Health;
    const int Damage = FPersonalCapacity::MaximumHealth - Wounded;
    Require(((Damage >= 15 && Damage <= 20) || Damage == 30) && Body.Kit.Active() == ECapacity::Heal, "Healing setup");
    Commands[0].Pressed = 0;
    Commands[0].Held = Fire;
    Commands[0].Focus = 165;
    Match.Step(Commands, 3);
    Require(!Body.Personal.Healing && Body.Health == Wounded && !Match.NumShots(), "Fire or sub-threshold focus activated healing");
    Commands[0].Focus = 166;
    Commands[0].FocusPressed = true;
    Match.Step(Commands, 3);
    Commands[0].FocusPressed = false;
    for (int I = 1; I < 12; ++I) { Match.Step(Commands, 3); }
    Require(Body.Personal.Healing && Body.Health == Wounded, "Healing toggled twice or healed too soon");
    for (int I = 0; I < 3; ++I) { Match.Step(Commands, 3); }
    Require(Body.Health == Wounded + 1, "Healing did not restore one point");
    Commands[0].Focus = 0;
    Match.Step(Commands, 3);
    Commands[0].Focus = 0; // A complete tap between sends still reaches the referee.
    Commands[0].FocusPressed = true;
    Match.Step(Commands, 3);
    Require(!Body.Personal.Healing, "Second focus edge did not deactivate healing");

    FPersonalCapacity Personal;
    int Health = 1;
    Personal.Toggle(ECapacity::Shield, Health);
    Personal.Toggle(ECapacity::Reflector, Health);
    Require(Personal.Absorb(63, true) == 0 && !Personal.Reflector() && Personal.Shield() == 87, "Reflector then shield");
    Require(Personal.Absorb(3, false) == 0 && Personal.Shield() == 84 && Personal.Deflection == 1, "Shield absorption");
    Personal.Toggle(ECapacity::Boost, Health);
    Personal.Advance(4.f, false, Health);
    Personal.Toggle(ECapacity::Boost, Health);
    Require(Personal.BoostSeconds == 1.f && Personal.Deflection == 0.f, "Boost refresh or impact fade");
    Personal.Advance(12.f, false, Health);
    Require(!Personal.Shield() && !Personal.BoostSeconds && Personal.Absorb(1, false) == 1, "Capacity expiration");
    Personal.Toggle(ECapacity::Boost, Health);
    Require(Personal.BoostSeconds == 0.f, "Boost recharge");
    Personal.Toggle(ECapacity::Heal, Health);
    for (int I = 0; I < 2500; ++I) { Personal.Advance(FSportMatch::RuleSeconds, true, Health); }
    Require(Health == 91 && !Personal.Healing && !Personal.HealRemaining, "Heal reserve exhausted after 90 points");
}

static void CheckPreparation()
{
    FMatchPreparation Setup;
    auto& Kit = Setup.LocalKit(0);
    Require(Setup.TeamSize == 2 && Setup.LocalSeat(1)==1, "Second controller joins Aqua");
    Require(Kit.Credits()==0 && Kit.Slots()==3 && Kit.Item(0)==ECapacity::Rifle && Kit.Item(1)==ECapacity::Grenade && Kit.Item(2)==ECapacity::Heal, "Starting equipment");
    Require(Kit.ReplaceStarting(ECapacity::Sniper) && Kit.Credits()==0, "Starting trade-in");
    Require(Kit.ReplaceStarting(ECapacity::Heal) && Kit.Item(2)==ECapacity::Sniper && Kit.Credits()==0,"Swap owned equipment");
    Require(Kit.RemoveStartingSlot() && Kit.Credits()==5 && Kit.Slots()==2,"Remove and refund");
    Require(Kit.AddStartingSlot() && Kit.Active()==ECapacity::Rifle && Kit.Credits()==0,"First available slot");
    Setup.SetFormat(4);
    Require(Setup.LocalSeat(1)==1 && Setup.LocalKit(0).Active()==ECapacity::Rifle,"Preserve team kit on resize");
    for (uint8_t Mask = 0; Mask < 16; ++Mask)
    {
        FMatchPreparation Lineup;
        Lineup.SetFormat(4);
        for (int Slot = 0; Slot < 4; ++Slot)
        {
            if (Mask & (1u << Slot)) { Require(Lineup.ChangeTeam(Slot, 15), "Choose opposing jersey"); }
        }
        for (int Slot = 0; Slot < 4; ++Slot)
        {
            Require((Lineup.LocalSeat(Slot) >= 4) == bool(Mask & (1u << Slot)), "Individual couch team");
        }
    }
    Setup.SetFormat(2);
    Require(Setup.PlayableLocals(4)==4 && !Setup.ChangeTeam(1,15),"Full opposition keeps current seats");
    Require(Setup.ChangeTeam(1,3) && Setup.LocalSeat(1)==2 && Setup.LocalSeat(0)==0,"Stable controller and jersey");
    Require(!Setup.ChangeTeam(2,3),"Disconnected controller cannot switch");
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
    Require(Match.Player(0).Kit.Active()==ECapacity::Rifle,"Starting kit applied to referee");
    FSportMatch Fresh(2);
    Fresh.ApplyPreparation(Setup);
    Require(Fresh.Tick()==0 && Fresh.Score(0)==0 && Fresh.Ball().Carrier==-1 && Fresh.Player(0).Kit.Credits()==0,"Fresh round from saved preparation");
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

static void CheckRegulation()
{
    using FBoard = FMatchScoreboard;
    constexpr int FinalStep = FBoard::RegulationSeconds * FBoard::StepsPerSecond;
    FBoard Normal, Equaliser, LastSecondWinner, Practice;
    Normal.Award(0);
    Normal.Award(0);
    Normal.Award(1); // The last scorer is not the winner on time.
    Equaliser.Award(0);
    Practice.SetPractice(true);
    for (int Step = 1; Step <= FinalStep; ++Step)
    {
        if (Step == FinalStep)
        {
            Equaliser.Award(1);
            LastSecondWinner.Award(1);
        }
        Normal.CompleteStep();
        Equaliser.CompleteStep();
        LastSecondWinner.CompleteStep();
        Practice.CompleteStep();
        Require(Normal.SecondsLeft() == 300 - Step / 120, "Scoreboard countdown rounding");
        if (Step < FinalStep) { Require(Normal.Winner() < 0 && !Equaliser.IsGoldenGoal(), "Early horn"); }
    }
    Require(Normal.Winner() == 0 && LastSecondWinner.Winner() == 1, "The crossing on the final step precedes the horn");
    Require(Equaliser.IsGoldenGoal() && Equaliser.Winner() < 0, "A final-step equaliser forces golden goal");
    Equaliser.Award(1);
    Require(Equaliser.Winner() == 1, "First overtime goal wins");
    Equaliser.Award(0);
    Require(Equaliser.Score(0) == 1, "Final result is immutable");
    Require(Practice.Winner() < 0 && !Practice.IsGoldenGoal(), "Practice has no horn");
}

static void CheckEndlessPractice()
{
    for (bool Endless : {false, true})
    {
        FSportMatch Match(2);
        Match.SetEndlessPractice(Endless);
        Match.EnableFleet(false);
        const int Goals = FMatchScoreboard::GoalLimit + (Endless ? 1 : 0);
        for (int Goal = 1; Goal <= Goals; ++Goal)
        {
            std::array<FSeatCommand, FSportMatch::MaxPlayers> Input {};
            if (Goal > 1)
            {
                Require(Match.Ball().PickupTeam == 1, "Conceding side owns the restart");
                for (int I = 0; I <= 270; ++I) { Match.Step(Input, 15); }
            }
            Match.Transport(0, {0, 0}, false);
            Match.Step(Input, 15);
            Require(Match.Ball().Carrier == 0, "Training kickoff pickup");
            Match.Transport(0, {24.95f, 0}, false);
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
            Require(Match.IsFinished() == (!Endless && Goal == FMatchScoreboard::GoalLimit), "Only regulation stops at twenty");
            if (!Match.IsFinished())
            {
                for (int I = 0; I < 210 && Match.WaitingForKickoff(); ++I) { Match.Step(Input, 15); }
                Require(!Match.WaitingForKickoff(), "Practice resumes on the same referee after a goal");
            }
        }
    }
}

static void CheckReturnPropulsors(bool Local)
{
    FSportMatch Match(3);
    Match.EnableFleet(false);
    std::array<FSeatCommand, FSportMatch::MaxPlayers> Input{};
    const auto Tick = [&]
    {
        if (Local)
        {
            Match.StepLocal(Input, 63);
            for (auto& Command : Input)
            {
                Command.Pressed = Command.Released = 0;
            }
            Match.StepLocal(Input, 63);
        }
        else
        {
            Match.Step(Input, 63);
        }
    };

    constexpr float Start = 10.65f, Lane = 4.95f;
    Match.Transport(3, {-Start, -Lane}, false);
    Input[3].Move = {1, 0};
    for (int I = 0; I < 20; ++I)
    {
        Tick();
        Require(!Match.ReturnPropulsorsOpen() && !Match.Player(3).CentreJump.StepsLeft, "Kickoff opened a propulsor");
    }
    Require(Match.Player(3).Position.X > -9.8f, "Kickoff control missed the propulsor");
    Input = {};
    Match.Transport(0, {}, false);
    Tick();
    Require(Match.Ball().Carrier == 0, "Jump fixture failed to gather");
    Match.Transport(0, {24.95f, 0}, false);
    Match.Transport(1, {-Start - 2.f, -Lane}, false);
    Match.Transport(2, {Start, 0}, false);
    Match.Transport(3, {-Start, -Lane}, false);
    Match.Transport(4, {Start, -Lane}, false);
    Match.Transport(5, {-Start, Lane}, false);
    Input[0].Aim = {1, 0};
    Input[0].Pressed = Input[0].Held = Shot;
    Tick();
    Input[0].Pressed = 0;
    for (int I = 0; I < 26; ++I)
    {
        Tick();
    }
    Input[0].Held = 0;
    Input[0].Released = Shot;
    Tick();
    Input = {};
    for (int I = 0; I < 90 && Match.Score(0) == 0; ++I)
    {
        Tick();
    }
    Require(Match.Score(0) == 1 && !Match.ReturnPropulsorsOpen(), "Propulsors lit before centre closure");
    for (int I = 0; I < 210 && Match.WaitingForKickoff(); ++I)
    {
        Tick();
    }
    Require(Match.ReturnPropulsorsOpen() && Match.Ball().PickupTeam == 1,
            "Post-goal priority did not open the propulsors");

    Match.Transport(1, {-Start, -Lane}, false);
    Match.Transport(3, {-15, -Lane}, false);
    Match.Transport(5, {-15, Lane}, false);
    // This player leaves home after the goal and reaches a plate of the correct colour.
    Match.Transport(4, {-Start, Lane}, false);
    Input[2].Move = {-1, 0};
    Input[1].Move = Input[4].Move = {1, 0};
    for (int I = 0; I < 26; ++I)
    {
        Tick();
        Require(!Match.Player(1).CentreJump.StepsLeft, "A player used an opponent's propulsor");
        Require(!Match.Player(2).CentreJump.StepsLeft, "A player jumped between the plates");
        Require(!Match.Player(4).CentreJump.StepsLeft, "A late invader used a return propulsor");
    }
    Require(Match.Player(1).Position.X > -9.8f && Match.Player(2).Position.X < 9.8f &&
                Match.Player(4).Position.X > -9.8f,
            "The negative controls did not reach their crossings");

    Input = {};
    Match.Transport(1, {-15, 9}, false);
    Match.Transport(2, {15, 9}, false);
    Match.Transport(4, {15, -9}, false);
    Match.Transport(0, {Start, Lane}, false);
    Match.Transport(3, {-Start, -Lane}, false);
    Input[0].Move = {-1, 0};
    Input[3].Move = {1, 0};
    for (int I = 0; I < 20 && (!Match.Player(0).CentreJump.StepsLeft || !Match.Player(3).CentreJump.StepsLeft); ++I)
    {
        Tick();
    }
    Require(Match.Player(0).CentreJump.StepsLeft && Match.Player(3).CentreJump.StepsLeft,
            "Both colours must provide a return after the same goal");
    const int Interrupted = Local ? 0 : 3, Returning = Local ? 3 : 0;
    Match.ApplyDamage(Interrupted, FPersonalCapacity::MaximumHealth);
    Require(Match.Player(Interrupted).IsDown() && !Match.Player(Interrupted).CentreJump.StepsLeft,
            "Knockout did not interrupt the jump");
    Input[0].Move = Input[3].Move = {};
    const float EntryLane = Match.Player(Returning).Position.Y;
    bool CrossedCentreInFlight = false;
    bool Landed = false;
    for (int I = 0; I < 42; ++I)
    {
        Tick();
        const auto& Runner = Match.Player(Returning);
        CrossedCentreInFlight |= Runner.CentreJump.StepsLeft && std::abs(Runner.Position.X) < .5f;
        if (Runner.CentreJump.StepsLeft)
        {
            Require(Runner.Position.Y == EntryLane, "Jump drifted from its entry lane");
        }
        else if (!Landed)
        {
            Require((Local ? Runner.Position.X : -Runner.Position.X) > 6.5f && std::abs(Runner.Position.X) < 6.8f,
                    "A jump failed to land just beyond the circle in its home half");
            Landed = true;
        }
        Require(Match.Ball().Carrier == -1 && Match.Ball().PickupTeam == 1, "A flight consumed the first pickup");
    }
    Require(CrossedCentreInFlight && Landed, "A return must cross the centre in flight and finish");

    Input = {};
    Match.Transport(Returning, {Local ? -Start : Start, Local ? -Lane : Lane}, false);
    Input[Returning].Move = {Local ? 1.f : -1.f, 0};
    for (int I = 0; I < 20; ++I)
    {
        Tick();
        Require(!Match.Player(Returning).CentreJump.StepsLeft, "The same player reused a return before the next goal");
    }
    Require(Match.ReturnPropulsorsOpen(), "Reuse control missed the active window");

    Input = {};
    Match.Transport(5, {-Start, Lane}, false);
    Input[5].Move = {1, 0};
    for (int I = 0; I < 20 && !Match.Player(5).CentreJump.StepsLeft; ++I)
    {
        Tick();
    }
    Require(Match.Player(5).CentreJump.StepsLeft, "A different player must retain their own return");
    Match.Transport(4, {}, false);
    Input = {};
    Tick();
    Require(Match.Ball().Carrier == 4 && !Match.ReturnPropulsorsOpen() && Match.Player(5).CentreJump.StepsLeft,
            "The correct pickup must close the propulsors and preserve a jump");
    auto Player = Match.Player(5);
    for (int I = 0; I < 24; ++I)
    {
        FSportMatch::AdvanceMovement(Player, {});
        Tick();
        Require(Player.CentreJump.StepsLeft == Match.Player(5).CentreJump.StepsLeft &&
                    std::abs(Player.Position.X - Match.Player(5).Position.X) < .001f,
                "Owner movement replay diverged from the authoritative flight");
    }
    Require(!Player.CentreJump.StepsLeft && Player.Position.X > 6.5f, "A jump did not finish after reopening");
}

static void CheckLocalPresentation()
{
    FSportMatch Match;
    Match.EnableFleet(false);
    const FPoint Start {0.f, 0.f};
    Match.Fire(Start, {12.f, 0.f}, 0, 1.f);
    Match.Warn({0.f, 6.f}, .1f, FSportMatch::RuleSeconds, -1);
    Match.StepLocal({}, 15);
    Require(Match.NumShots() == 1, "Local projectile remains in flight");
    const auto& Shot = Match.Projectile(0);
    const FPoint Middle = Shot.PreviousPosition.InterpolateTo(Shot.Position, .5f);
    Require(Shot.PreviousPosition.X == Start.X && std::abs(Middle.X - .05f) < .00001f, "Local projectile midpoint");
    Require(Match.NumEffects() == 1 && Match.Effect(0).Kind == FCourtEffect::Blast, "Blast begins at detonation");
    const float Born = Match.Effect(0).BornSeconds;
    Require(Born > Shot.BornSeconds, "Projectile and blast carry their own event times");
    const int FinalBlastStep = static_cast<int>(.46f / FSportMatch::RuleSeconds);
    for (int I = 0; I < FinalBlastStep; ++I) { Match.StepLocal({}, 15); }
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

int WriteRescueTrace(const char* Output, bool Optics = false);
int CheckRelayPractice();
int CheckRecoveryPractice();
int WriteFleetServiceTrace(const char* Output);
int WriteLockerTrace(const char* Inputs, const char* Output);
int WriteActionTrace(const char* Cases, const char* Output);
int WriteMovementTrace(const char* InputFile, const char* OutputFile);

int main(int Argc, char** Argv)
{
#ifdef SKIRMBALL_RIG_REHEARSAL
    if (Argc == 5 && std::strcmp(Argv[1], "--ball-rig") == 0) { return RunRigRehearsal(false, Argv[2], Argv[3], Argv[4]); }
    if (Argc == 5 && std::strcmp(Argv[1], "--exhibition-rig") == 0) { return RunRigRehearsal(true, Argv[2], Argv[3], Argv[4]); }
#endif
    if (Argc == 2 && std::strcmp(Argv[1], "--relay") == 0) { return CheckRelayPractice(); }
    if (Argc == 2 && std::strcmp(Argv[1], "--recovery") == 0) { return CheckRecoveryPractice(); }
    if (Argc == 3 && std::strcmp(Argv[1], "--rescue") == 0) { return WriteRescueTrace(Argv[2]); }
    if (Argc == 3 && std::strcmp(Argv[1], "--rescue-optics") == 0) { return WriteRescueTrace(Argv[2], true); }
    if (Argc == 3 && std::strcmp(Argv[1], "--fleet-service") == 0) { return WriteFleetServiceTrace(Argv[2]); }
    if (Argc == 4 && std::strcmp(Argv[1], "--lockers") == 0) { return WriteLockerTrace(Argv[2], Argv[3]); }
    if (Argc == 5 && std::strcmp(Argv[1], "--exhibition-shots") == 0) { return WriteExhibitionTrace(std::atoi(Argv[3]), Argv[4], std::atoi(Argv[2])); }
    if (Argc == 4 && std::strcmp(Argv[1], "--exhibition") == 0) { return WriteExhibitionTrace(std::atoi(Argv[2]), Argv[3]); }
    if (Argc == 4 && std::strcmp(Argv[1], "--action-trace") == 0) { return WriteActionTrace(Argv[2], Argv[3]); }
    if (Argc == 4 && std::strcmp(Argv[1], "--ball-trace") == 0) { return WriteBallTrace(Argv[2], Argv[3]); }
    if (Argc == 4 && std::strcmp(Argv[1], "--ball-geometry") == 0) { return WriteBallTrace(Argv[2], Argv[3], true); }
    if (Argc == 4 && std::strcmp(Argv[1], "--movement-trace") == 0) { return WriteMovementTrace(Argv[2], Argv[3]); }
    if (Argc == 2 && std::strcmp(Argv[1], "--benchmark") == 0) { Measure(false); Measure(true); return 0; }
    CheckPoseGeometry();
    CheckPersonalCapacities();
    CheckLocalPresentation();
    CheckRegulation();
    CheckEndlessPractice();
    CheckReturnPropulsors(false);
    CheckReturnPropulsors(true);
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
