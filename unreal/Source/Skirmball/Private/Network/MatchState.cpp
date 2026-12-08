#include "MatchState.h"
#include "SnapshotProbe.h"
#include "Misc/CommandLine.h"

#include "../Match/SportMatch.h"
#include "../Match/SportCourt.h"
#include "Net/UnrealNetwork.h"

namespace
{
FIntPoint Centimeters(Skirmball::FPoint Position)
{
    return {FMath::RoundToInt(Position.X * 100.f), FMath::RoundToInt(Position.Y * 100.f)};
}
}

AMatchState::AMatchState()
{
    SetNetUpdateFrequency(60.f);
    SetMinNetUpdateFrequency(60.f);
}

void AMatchState::Capture(const Skirmball::FSportMatch& Match)
{
    Frame.Cues.Reset();
    auto AddCue = [&](uint8 Kind, Skirmball::FPoint At, float Radius, uint32 Born, uint8 Value)
    {
        auto& Cue = Frame.Cues.AddDefaulted_GetRef();
        Cue.At = Centimeters(At);
        Cue.Radius = FMath::RoundToInt(Radius * 100.f);
        Cue.Born = static_cast<uint16>(Born);
        Cue.Value = Value;
        Cue.Kind = Kind;
    };
    for (int I = 0; I < Match.NumEffects(); ++I)
    {
        const auto& E = Match.Effect(I);
        AddCue(E.Kind ? FCourtCue::Blast : FCourtCue::Impact, E.Position, E.Radius, E.Tick, E.Value);
    }
    for (int I = 0; I < Match.NumWarnings(); ++I)
    {
        const auto& W = Match.Warning(I);
        AddCue(FCourtCue::Warning, W.Center, W.Radius, Match.Tick() - FMath::RoundToInt((W.Duration - W.Delay) * 60.f), 0);
    }
    for (int I = 0; I < Match.Fleet().DirtCount(); ++I)
    {
        AddCue(FCourtCue::Wreck, Match.Fleet().Dirt(I), 0, 0, 0);
    }
    Frame.Emitters.SetNum(Match.NumEmitters());
    for (int I = 0; I < Match.NumEmitters(); ++I)
    {
        const auto& E = Match.Emitter(I);
        auto& View = Frame.Emitters[I];
        View.At = Centimeters(E.Position);
        View.Born = static_cast<uint16>(Match.Tick() - FMath::RoundToInt(E.Age * 60.f));
        View.Owner = E.Owner;
        View.Flags = (E.bMobile ? 1 : 0) | (E.bOffensive ? 2 : 0);
        View.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(E.Heading.Y, E.Heading.X) * (256.f / (2.f * PI))));
        View.Cooldown = FMath::RoundToInt(FMath::Clamp(E.Cooldown, 0.f, 1.f) * 255.f);
    }
#if !UE_BUILD_SHIPPING
    static const bool Review = FParse::Param(FCommandLine::Get(), TEXT("SkirmballHealingReview"));
    if (Review && (Frame.Tick == 0 || !Frame.Gestures.IsValidIndex(0) ||
        bool(Frame.Gestures[0].Effects & 16) != Match.Player(0).Personal.Healing))
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball healing tick=%u active=%d"), Match.Tick(), int(Match.Player(0).Personal.Healing));
    }
#endif
    if (GetNetMode() != NM_Standalone && Frame.Tick != Match.Tick())
    {
        if (Frame.Tick + 1 == Match.Tick() && Frame.Players.Num())
        {
            if (Frame.BallHistory.Num() == FMatchFrame::PreviousBallTicks) { Frame.BallHistory.RemoveAt(0, 1, EAllowShrinking::No); }
            Frame.BallHistory.Add(Frame.CurrentBall());
        }
        else { Frame.BallHistory.Reset(); }
    }
    Frame.Tick = Match.Tick();
    Frame.HomeSize = Match.TeamCount(0);
    Frame.Home = Match.Score(0);
    Frame.Away = Match.Score(1);
    Frame.bFinished = Match.IsFinished();
    Frame.Carrier = Match.Ball().Carrier;
    Frame.BallHeight = FMath::RoundToInt(Match.Ball().Height*100.f);
    const auto& Ball = Match.Ball();
    Frame.BallFlight = Ball.FlightSeconds > 0 ? Ball.FlightKind : 0;
    Frame.BallLaunchTick = static_cast<uint16>(Ball.LaunchTick);
    Frame.bWaitingForKickoff = Match.WaitingForKickoff();
    Frame.BallBearing = Ball.Velocity.LengthSquared()>.04f ?
        FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Ball.Velocity.Y,Ball.Velocity.X))*100.f) : 1700;
    Frame.BallRotation = FMath::RoundToInt(FMath::UnwindDegrees(FMath::RadiansToDegrees(Ball.OrientationRadians)) * 100.f);
    Frame.LastScorer = Match.Scorer();
    Frame.LastGoal = Match.GoalTick();
    Frame.GoalY = FMath::RoundToInt(Match.GoalHeightOnCourt()*100.f);
    Frame.GateMask = 0;
    Frame.SoldHome = Match.Room(0).SoldMask(); Frame.SoldAway = Match.Room(1).SoldMask();
    Frame.Ball = Centimeters(Match.Ball().Position);
    Frame.Players.SetNum(Match.NumPlayers());
    Frame.Velocities.SetNum(Match.NumPlayers());
    Frame.Equipment.SetNum(Match.NumPlayers());
    Frame.BallCharge = Match.Ball().Charge;
    Frame.ChargePower = FMath::RoundToInt(FMath::Clamp(Match.Ball().ChargeSeconds / .65f, 0.f, 1.f)*255.f);
    Frame.Gestures.SetNum(Match.NumPlayers());
    Frame.Heading.SetNum(Match.NumPlayers());
    Frame.Pose.SetNum(Match.NumPlayers());
    Frame.Status.SetNum(Match.NumPlayers());
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        Frame.Players[I] = Centimeters(Match.Player(I).Position);
        const auto& Player = Match.Player(I);
        auto& Gesture = Frame.Gestures[I];
        Gesture.MoveX = FMath::RoundToInt(FMath::Clamp(Player.LastMove.X, -1.f,1.f)*127.f);
        Gesture.MoveY = FMath::RoundToInt(FMath::Clamp(Player.LastMove.Y, -1.f,1.f)*127.f);
        Gesture.Sight = FMath::RoundToInt(FMath::Atan2(Player.Sight.Y,Player.Sight.X)*10000.f);
        Gesture.DashAge = FMath::RoundToInt(FMath::Clamp(Player.DashTravel/19.f,0.f,1.f)*255.f);
        Gesture.LastThrow = static_cast<uint16>(Player.GestureTick);
        Gesture.LastShot = static_cast<uint16>(Player.WeaponTick);
        Gesture.Kind = Player.GestureAge < 2.f ? Player.Gesture : 0;
        Gesture.Target = Player.Lock >= 0 && Player.Lock < Match.NumPlayers() ? Player.Lock : -1;
        Gesture.Receiver = Player.Receiver;
        Gesture.Contact = Centimeters(Player.Contact);
        Gesture.ContactYaw = FMath::RoundToInt(FMath::UnwindRadians(Player.ContactYaw) * 10000.f);
        Gesture.DashHeading = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Player.DashDirection.Y, Player.DashDirection.X) * (256.f / (2.f * PI))));
        Gesture.Power = static_cast<uint8>(FMath::RoundToInt(Player.GesturePower * 255.f));
        Gesture.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Player.ThrowDirection.Y, Player.ThrowDirection.X) * (256.f/(2.f*PI))));
        Gesture.Effects = (Player.Focus > 33 ? 1 : 0) | (Player.Personal.Healing ? 16 : 0) | (Player.Personal.BoostSeconds > 0 ? 4 : 0)
            | (Player.WeaponTick && Match.Tick() - Player.WeaponTick < 90 ? 8 : 0)
            | (Player.bGather && Player.GestureAge < 2.f ? 32 : 0) | (Player.IsDown() ? 64 : 0);
        Gesture.Shield = Player.Personal.Shield;
        Gesture.Reflector = Player.Personal.Reflector;
        Gesture.Deflection = FMath::RoundToInt(Player.Personal.Deflection * 255.f);
        if (Player.RoomDelay > 0 || (!Player.bInLocker && (Player.Position - Skirmball::FSportCourt::Gate(4 + Player.Team)).LengthSquared() < 12.f))
            { Frame.GateMask |= 1u << (4 + Player.Team); }
        Frame.Status[I] = Player.Health;
        Frame.Equipment[I] = static_cast<uint8>(Player.Kit.Active());
        Frame.Velocities[I] = Centimeters(Player.Velocity);
        Frame.Heading[I] = FMath::RoundToInt(FMath::Atan2(Player.Facing.Y, Player.Facing.X) * 10000.f);
        Frame.Pose[I] = (Player.DashSeconds > 0.f ? 1 : 0) | (Player.Velocity.LengthSquared() > .2f ? 2 : 0) | (Player.bInLocker ? 4 : 0) | (Player.Cover >= 0 && !Player.bPeeking ? 8 : 0) | (Player.bGuard ? 16 : 0) | (Player.Cover >= 0 ? 32 : 0);
    }
    Frame.Robots.SetNum(Match.Fleet().Count());
    Frame.RobotViews.SetNum(Match.Fleet().Count());
    for (int I = 0; I < Match.Fleet().Count(); ++I)
    {
        const auto& Robot = Match.Fleet().Unit(I);
        if ((Robot.Position - Skirmball::FSportCourt::Gate(Robot.Gate)).LengthSquared() < 16.f) { Frame.GateMask |= 1u << Robot.Gate; }
        Frame.Robots[I] = Centimeters(Robot.Position);
        auto& View = Frame.RobotViews[I];
        View.Role = static_cast<uint8>(Robot.Role);
        View.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Robot.Heading.Y, Robot.Heading.X) * (256.f / (2.f * PI))));
        View.Id = Robot.Id;
        View.Pose = (Robot.bReturning ? 1 : 0) | ((Robot.AttackCount & 1) << 1);
        View.StartTick = static_cast<uint16>(Match.Tick() - FMath::RoundToInt(Robot.Age * 60.f));
        View.ActionTick = static_cast<uint16>(Match.Tick() - FMath::RoundToInt(Robot.ActionAge * 60.f));
    }
    Frame.Shots.SetNum(Match.NumShots());
    Frame.ShotViews.SetNum(Match.NumShots());
    for (int I = 0; I < Match.NumShots(); ++I)
    {
        const auto& Shot = Match.Projectile(I);
        Frame.Shots[I] = Centimeters(Shot.Position);
        auto& View = Frame.ShotViews[I];
        View.Id = Shot.Id;
        View.Born = static_cast<uint16>(Shot.Born);
        View.Team = Shot.Team;
        View.Style = Shot.Style;
        View.Radius = FMath::Clamp(FMath::RoundToInt(Shot.Radius * 100.f), 0, 255);
        View.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Shot.Velocity.Y, Shot.Velocity.X) * (256.f / (2.f * PI))));
    }
#if !UE_BUILD_SHIPPING
    RecordSnapshot(Frame);
#if UE_SERVER
    static const bool bTraceView = FParse::Param(FCommandLine::Get(), TEXT("SkirmballViewReference"));
    if (bTraceView)
    {
        FString Points;
        for (int I = 0; I < Match.NumPlayers(); ++I)
        {
            const auto& P = Match.Player(I);
            Points += FString::Printf(TEXT(" %.4f,%.4f,%.4f,%.4f"), P.Position.X, P.Position.Y, P.Facing.X, P.Facing.Y);
        }
        UE_LOG(LogTemp, Display, TEXT("Skirmball view reference %u %.4f,%.4f %d,%u,%u%s"),
               Frame.Tick, Ball.Position.X, Ball.Position.Y, int(Frame.Carrier), Frame.BallFlight, Frame.BallCharge, *Points);
    }
#endif
#endif
}

void AMatchState::SetReceipt(int Seat, uint32 Sequence)
{
    if (Frame.Receipts.Num() <= Seat) { Frame.Receipts.SetNumZeroed(Seat + 1); }
    Frame.Receipts[Seat] = Sequence;
}

void AMatchState::OnRep_Frame()
{
#if !UE_BUILD_SHIPPING
    RecordSnapshot(Frame);
#endif
    RemoteHistory.Receive(Frame, FPlatformTime::Seconds());
}

FMatchView AMatchState::SampleView(double Now)
{
    return RemoteHistory.Sample(Frame, Now);
}

void AMatchState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMatchState, Frame);
}
