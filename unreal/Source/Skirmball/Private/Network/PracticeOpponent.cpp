#include "PracticeOpponent.h"

#if !UE_BUILD_SHIPPING
#include "MatchController.h"
#include "MatchState.h"
#include "../Match/SportMatch.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
Skirmball::FPoint Meters(FIntPoint Point)
{
    return {Point.X * .01f, Point.Y * .01f};
}

Skirmball::FPracticeCourtView ObserveCourt(const FMatchFrame& Frame, int Seat)
{
    Skirmball::FPracticeCourtView View;
    View.Tick = Frame.Tick;
    View.GoalTick = Frame.LastGoal;
    View.RestartTeam = Frame.RestartTeam;
    View.Carrier = Frame.Carrier;
    View.Ball = Meters(Frame.Ball);
    if (Frame.Carrier < 0 && !Frame.bWaitingForKickoff && !Frame.BallHistory.IsEmpty())
    {
        const auto& Previous = Frame.BallHistory.Last();
        if (Previous.Carrier < 0 && Previous.Flight == Frame.BallFlight && !Previous.bWaiting)
        {
            View.BallVelocity = (View.Ball - Meters(Previous.At)) * 60.f;
        }
    }
    View.Receiver = Frame.Gestures[Seat].Receiver;
    for (int I = 0; I < 8; ++I)
    {
        View.Positions[I] = Meters(Frame.Players[I]);
        View.Velocities[I] = Meters(Frame.Velocities[I]);
        View.Active[I] = Frame.Status[I] > 0;
    }
    return View;
}

int StartingSeat()
{
    int Seat = -1;
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballPracticeStartSeat="), Seat);
    return Seat;
}

int8 Axis(float Value)
{
    return static_cast<int8>(FMath::RoundToInt(FMath::Clamp(Value, -1.f, 1.f) * 127.f));
}
}

Skirmball::FSeatCommand FPracticeOpponent::TeamCommand(const FMatchFrame& Frame, int Seat, Skirmball::FBall& Ball)
{
    using namespace Skirmball;
    std::array<FChallenger, FSportMatch::MaxPlayers> Players {};
    const int Count = Frame.Players.Num();
    if (Count > static_cast<int>(Players.size()) || Frame.HomeSize == 0 || Frame.HomeSize >= Count) { return {}; }
    if (Frame.Tick < LastTick || Frame.LastGoal != LastGoal)
    {
        Roles = {};
        Decision = {};
        LastTick = 0;
        BallVelocity = {};
    }
    if (Frame.Tick != LastTick)
    {
        const uint32 Elapsed = Frame.Tick - LastTick;
        BallVelocity = LastTick && Elapsed <= 12 && Frame.Carrier < 0 && !Frame.bWaitingForKickoff
            ? (Ball.Position - LastBall) * (60.f / Elapsed) : FPoint{};
        LastTick = Frame.Tick;
        LastGoal = Frame.LastGoal;
        LastBall = Ball.Position;
    }
    Ball.Velocity = BallVelocity;
    const int Team = Seat < Frame.HomeSize ? 0 : 1;
    const auto Position = Meters(Frame.Players[Seat]);
    FPoint Threat;
    float Best = 12.f * 12.f;
    bool Found = false;
    auto Consider = [&](FPoint At)
    {
        const float Distance = (At - Position).LengthSquared();
        if (Distance < Best) { Best = Distance; Threat = At; Found = true; }
    };
    for (int I = 0; I < Count; ++I)
    {
        auto& Player = Players[I];
        Player.Position = Meters(Frame.Players[I]);
        Player.Velocity = Meters(Frame.Velocities[I]);
        Player.Team = I < Frame.HomeSize ? 0 : 1;
        Player.Health = Frame.Status[I];
        Player.bTransported = (Frame.Gestures[I].Effects & 64) != 0;
        Player.bInLocker = (Frame.Pose[I] & 4) != 0;
        if (Player.Team != Team && !Player.IsDown() && !Player.bInLocker) { Consider(Player.Position); }
    }
    const float Heading = Frame.Heading[Seat] * .0001f;
    Players[Seat].Facing = {FMath::Cos(Heading), FMath::Sin(Heading)};
    for (int I = 0; I < Frame.RobotViews.Num(); ++I)
    {
        const auto Role = static_cast<EFleetRole>(Frame.RobotViews[I].Role);
        if (!(Frame.RobotViews[I].Pose & 4) && Role != EFleetRole::Cleaner && Role != EFleetRole::Ambulance) { Consider(Meters(Frame.Robots[I])); }
    }
    Ball.PickupTeam = !Frame.bWaitingForKickoff && Frame.PriorityStepsLeft ? Frame.RestartTeam : -1;
    const bool Delivering = !Frame.bFinished && Frame.bWaitingForKickoff && Frame.RestartStepsLeft <= 150;
    const FTeamTacticsView View{Players.data(), Frame.HomeSize, Count, Ball, Frame.Tick / 60.f, Delivering};
    View.ReviewRoles(Team, EAiLevel::High, Roles, FSportMatch::StepSeconds);
    return View.ChooseCommand(Seat, EAiLevel::High, Roles, Decision,
        static_cast<ECapacity>(Frame.Equipment[Seat]), Found ? &Threat : nullptr);
}

void FPracticeOpponent::ChooseThroughPass(const FMatchFrame& Frame, int Seat, Skirmball::FSeatCommand& Command)
{
    using namespace Skirmball;
    if (Frame.Carrier != Seat)
    {
        if (Frame.Carrier >= 0) { LastPasser = Frame.Carrier; }
        ThroughReceiver = -1;
        return;
    }
    if (Command.Pressed & Pass)
    {
        const int Mate = Frame.Gestures[Seat].Receiver;
        ++PassAttempts;
        // A supporting runner may receive in space. Keep a direct return available to the previous passer.
        if (PassAttempts % 2 == 1 && Frame.Players.IsValidIndex(Mate) && Mate != LastPasser &&
            Frame.Status[Mate] && !(Frame.Pose[Mate] & 4))
        {
            ThroughReceiver = Mate;
        }
    }
    if (ThroughReceiver < 0) { return; }
    const FPoint Receiver = Meters(Frame.Players[ThroughReceiver]);
    const FPoint Lead = Receiver + Meters(Frame.Velocities[ThroughReceiver]) * .28f - Meters(Frame.Players[Seat]);
    if (Lead.LengthSquared() > .01f) { Command.Move = Lead.Normalized(); }
    const auto Convert = [](uint8 Buttons) -> uint8 { return (Buttons & Pass) ? uint8((Buttons & ~Pass) | Through) : Buttons; };
    Command.Held = Convert(Command.Held);
    Command.Pressed = Convert(Command.Pressed);
    const bool Completed = (Command.Released & Pass) != 0;
    Command.Released = Convert(Command.Released);
    if (Completed) { ThroughReceiver = -1; }
}

Skirmball::FSeatCommand FPracticeOpponent::DelayedInput(const Skirmball::FSeatCommand& Command, int Seat)
{
    // One output per local input tick preserves button edges and charge duration.
    const int DelayTicks = 8 + (Seat * 5) % 7;
    const auto Result = ReactionQueue[ReactionIndex];
    ReactionQueue[ReactionIndex] = Command;
    ReactionIndex = (ReactionIndex + 1) % DelayTicks;
    return Result;
}

FSeatSample FPracticeOpponent::Sample(const AMatchState* State, int Seat, uint32 Sequence)
{
    FSeatSample Sample;
    Sample.Sequence = Sequence;
    if (!State) { return Sample; }

    const FMatchFrame& Frame = State->GetFrame();
    if (!Frame.Players.IsValidIndex(Seat) || !Frame.Status.IsValidIndex(Seat)) { return Sample; }

    static const bool VisitLockers = FParse::Param(FCommandLine::Get(), TEXT("SkirmballLockerReview"));
    if (VisitLockers)
    {
        if (Frame.Receipts.Num() != Frame.Players.Num() || Frame.Receipts.Contains(0u)) { return Sample; }
        const int Team = Seat < Frame.HomeSize ? 0 : 1;
        if (Seat != (Team == 0 ? 0 : Frame.HomeSize)) { return Sample; }
        const Skirmball::FLockerRoom Room(Team == 0 ? Frame.HomeSize : Frame.Players.Num() - Frame.HomeSize, Team);
        const auto Position = Meters(Frame.Players[Seat]);
        const bool Inside = (Frame.Pose[Seat] & 4) != 0;
        const bool Sold = ((Team == 0 ? Frame.SoldHome : Frame.SoldAway) & 1u) != 0;
        bPurchasedInReview |= Inside && Sold;
        if (bPurchasedInReview && !Inside) { return Sample; }
        const auto Station = Room.ToLocal(Room.Station(0));
        const auto Local = Room.ToLocal(Position);
        const auto Speed = Meters(Frame.Velocities[Seat]);
        // Approach the front of the console. Cutting through the gap between consoles can trap a late input.
        bAtReviewStationRow |= Inside && FMath::Abs(Local.Y - Station.Y) < .3f && Speed.LengthSquared() < .6f;
        const auto Target = bAtReviewStationRow ? Room.Station(0) : Room.ToWorld({0, Station.Y});
        const auto Waypoint = bPurchasedInReview ? Room.ToWorld({0, -2.5f}) : Target;
        const auto Move = ((Waypoint - Position) * .55f - Speed * .17f).Limited(.42f);
        Sample.X = Axis(Move.X);
        Sample.Y = Axis(Move.Y);
        if (!bPurchasedInReview && Inside && (Room.Station(0) - Position).LengthSquared() < 2.8f)
        {
            Sample.Held = Sequence % 18 < 7 ? Skirmball::Shot : 0;
            Sample.Pressed = Sequence % 18 == 0 ? Skirmball::Shot : 0;
            Sample.Released = Sequence % 18 == 7 ? Skirmball::Shot : 0;
        }
        return Sample;
    }

    // A hosted practice can wait for the operator's first movement before chasing the ball.
    static const int StartSeat = StartingSeat();
    bStarted |= StartSeat < 0 ||
        (Frame.Receipts.IsValidIndex(StartSeat) && Frame.Receipts[StartSeat] != 0 &&
         Frame.Velocities.IsValidIndex(StartSeat) && Frame.Velocities[StartSeat] != FIntPoint::ZeroValue);

    static const bool bPassingDrill = FParse::Param(FCommandLine::Get(), TEXT("SkirmballPassingDrill"));
    static const bool bSimulatedPlayer = FParse::Param(FCommandLine::Get(), TEXT("SkirmballSimulatedPlayer"));
    const bool bAllConnected = (!bPassingDrill && !bSimulatedPlayer) || (Frame.Receipts.Num() == 8 && !Frame.Receipts.Contains(0u));
    if (bAllConnected && bStarted && Frame.Status[Seat] && !Frame.bFinished)
    {
        const int Team = Seat < Frame.HomeSize ? 0 : 1;
        const int CarrierTeam = Frame.Carrier < 0 ? -1 : int(Frame.Carrier >= Frame.HomeSize);
        Skirmball::FBall Ball;
        Ball.Position = Meters(Frame.Ball);
        Ball.Carrier = Frame.Carrier;
        Ball.Charge = Frame.BallCharge;
        Ball.ChargeSeconds = Frame.ChargePower * (.65f / 255.f);

        const Skirmball::FChallengerBotView View{Seat, Team, CarrierTeam, Meters(Frame.Players[Seat]),
            {Team == 0 ? 1.f : -1.f, 0.f}, Ball};
        static const bool bTeamTactics = FParse::Param(FCommandLine::Get(), TEXT("SkirmballTeamTactics"));
        static const bool bRelay = FParse::Param(FCommandLine::Get(), TEXT("SkirmballRelayExercise"));
        static const bool bRecovery = FParse::Param(FCommandLine::Get(), TEXT("SkirmballRecoveryExercise"));
        const bool bExercise = (bRelay || bRecovery) && Frame.Players.Num() == 8 && Frame.HomeSize == 4;
        Skirmball::FSeatCommand Command;
        if (bExercise)
        {
            const auto Court = ObserveCourt(Frame, Seat);
            Command = bRecovery ? Recovery.Choose(Court, Seat) : Relay.Choose(Court, Seat);
        }
        else
        {
            Command = (bTeamTactics || bSimulatedPlayer) ? TeamCommand(Frame, Seat, Ball) : View.ChooseCommand(Skirmball::EAiLevel::Low);
        }
        if (bSimulatedPlayer)
        {
            static const bool bReviewSituations = FParse::Param(FCommandLine::Get(), TEXT("SkirmballSituationReview"));
            if (bReviewSituations && !bExercise) { ChooseThroughPass(Frame, Seat, Command); }
            Command = DelayedInput(Command, Seat);
        }
        Sample.Focus = Command.Focus;
        Sample.Receiver = Command.Receiver;
        Sample.X = Axis(Command.Move.X);
        Sample.Y = Axis(Command.Move.Y);
        Sample.AimX = Axis(Command.Aim.X);
        Sample.AimY = Axis(Command.Aim.Y);
        Sample.Held = Command.Held;
        Sample.Pressed = Command.Pressed;
        Sample.Released = Command.Released;
        if (bPassingDrill && Frame.Carrier != Seat && (Seat == 1 || Seat == 5) && (Sequence + Seat * 23) % 240 < 18)
        {
            Sample.Held |= Skirmball::Fire;
            Sample.AimX = Team ? -127 : 127;
            Sample.AimY = 0;
        }
        if (bPassingDrill && Frame.Carrier == Seat)
        {
            // Drive the regular charge/release input through the connection. The referee selects the receiver and resolves contact.
            const uint8 Action = Ball.Charge ? Ball.Charge : ((Frame.Tick / 180) % 3 == 2 ? Skirmball::Shot : Skirmball::Pass);
            Sample.Pressed = Ball.Charge ? 0 : Action;
            Sample.Released = Ball.ChargeSeconds >= .28f ? Action : 0;
            Sample.Held = Sample.Released ? 0 : Action;
            if (Action == Skirmball::Pass)
            {
                const int Start = Team ? Frame.HomeSize : 0;
                const int Count = Team ? Frame.Players.Num() - Start : Frame.HomeSize;
                const int Next = Start + (Seat - Start + 1) % Count;
                const FVector2D Aim = FVector2D(Frame.Players[Next] - Frame.Players[Seat]).GetSafeNormal();
                Sample.AimX = Axis(Aim.X);
                Sample.AimY = Axis(Aim.Y);
                Sample.Focus = 180;
            }
        }
        else if (bPassingDrill && (Sequence + 23 * Seat) % 180 == 1)
        {
            Sample.Pressed |= Skirmball::Dash;
        }
    }

    if (bSimulatedPlayer && (!bAllConnected || !bStarted || !Frame.Status[Seat] || Frame.bFinished))
    {
        ReactionQueue = {};
        ReactionIndex = 0;
    }
    if (Sequence % 180 == 0)
    {
        const uint32 Receipt = Frame.Receipts.IsValidIndex(Seat) ? Frame.Receipts[Seat] : 0;
        UE_LOG(LogTemp, Display, TEXT("Skirmball practice seat=%d seq=%u ack=%u tick=%u active=%d move=%d,%d robots=%d score=%u-%u"),
            Seat, Sequence, Receipt, Frame.Tick, int(bStarted), int(Sample.X), int(Sample.Y), Frame.Robots.Num(), Frame.Home, Frame.Away);
    }
    return Sample;
}
#endif
