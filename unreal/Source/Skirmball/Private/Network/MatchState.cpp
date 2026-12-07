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
#if !UE_BUILD_SHIPPING
    static const bool Review = FParse::Param(FCommandLine::Get(), TEXT("SkirmballHealingReview"));
    if (Review && (Frame.Tick == 0 || !Frame.Gestures.IsValidIndex(0) ||
        bool(Frame.Gestures[0].Effects & 16) != Match.Player(0).Personal.Healing))
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball healing tick=%u active=%d"), Match.Tick(), int(Match.Player(0).Personal.Healing));
    }
#endif
    Frame.Tick = Match.Tick();
    Frame.HomeSize = Match.TeamCount(0);
    Frame.Home = Match.Score(0);
    Frame.Away = Match.Score(1);
    Frame.Carrier = Match.Ball().Carrier;
    Frame.BallHeight = FMath::RoundToInt(Match.Ball().Height*100.f);
    const auto& Ball = Match.Ball();
    Frame.BallFlight = Ball.FlightSeconds > 0 ? Ball.FlightKind : 0;
    Frame.BallLaunchTick = Frame.BallFlight ? static_cast<uint16>(Match.Tick()-FMath::RoundToInt(Ball.FlightAge*60.f)) : 0;
    Frame.BallBearing = Ball.Velocity.LengthSquared()>.04f ?
        FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Ball.Velocity.Y,Ball.Velocity.X))*100.f) : 1700;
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
        Gesture.Kind = Match.Tick() - Player.GestureTick < 120 ? Player.Gesture : 0;
        Gesture.Power = Player.GesturePower;
        Gesture.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Player.ThrowDirection.Y, Player.ThrowDirection.X) * (256.f/(2.f*PI))));
        Gesture.Effects = (Player.Focus > 33 ? 1 : 0) | (Player.Personal.Healing ? 16 : 0) | (Player.Personal.BoostSeconds > 0 ? 4 : 0)
            | (Player.WeaponTick && Match.Tick() - Player.WeaponTick < 90 ? 8 : 0);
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
        View.Pose = 0;
        float Elapsed = Robot.Age;
        using Skirmball::EFleetRole;
        if (Robot.Role == EFleetRole::Carrier) { View.Pose = Robot.bReturning ? 3 : Robot.Age > 2.8f ? 4 : 0; }
        else if (Robot.Role == EFleetRole::Barricade) { View.Pose = Robot.Age > 4.f ? 2 : 0; }
        else if (Robot.Age - Robot.LastAttackAge < .8f) { View.Pose = 1; Elapsed = Robot.Age - Robot.LastAttackAge; }
        View.StartTick = static_cast<uint16>(Match.Tick() - FMath::RoundToInt(Elapsed * 60.f));
    }
    Frame.Shots.SetNum(Match.NumShots());
    for (int I = 0; I < Match.NumShots(); ++I) { Frame.Shots[I] = Centimeters(Match.Projectile(I).Position); }
#if !UE_BUILD_SHIPPING
    RecordSnapshot(Frame);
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
    const double Now = FPlatformTime::Seconds();
    for (int I = 0; I < Frame.Players.Num() && I < 8; ++I)
    {
        const FVector2D At(Frame.Players[I]);
        const bool bTeleported = FVector2D::DistSquared(LastConfirmed[I], At) > 400.f * 400.f;
        PreviousPositions[I] = PreviousTick && !bTeleported ? LastConfirmed[I] : At;
        LastConfirmed[I] = At;
    }
    InterpolationSeconds = PreviousTick ? FMath::Clamp((Frame.Tick - PreviousTick) / 60.0, 1.0 / 60.0, .1) : 1.0 / 60.0;
    BlendStartTick = PreviousTick ? PreviousTick : Frame.Tick;
    ReceivedAt = Now;
    PreviousTick = Frame.Tick;
}

double AMatchState::BlendFraction() const
{
    return FMath::Clamp((FPlatformTime::Seconds() - ReceivedAt) / InterpolationSeconds, 0.0, 1.0);
}

float AMatchState::PresentationSeconds() const
{
    if (HasAuthority() || !PreviousTick) { return Frame.Tick / 60.f; }
    return float((BlendStartTick + (Frame.Tick - BlendStartTick) * BlendFraction()) / 60.);
}

FVector2D AMatchState::SmoothedPlayer(int Seat) const
{
    const FVector2D Confirmed(Frame.Players[Seat]);
    if (HasAuthority() || PreviousTick == 0) { return Confirmed; }
    return FMath::Lerp(PreviousPositions[Seat], Confirmed, BlendFraction());
}

void AMatchState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMatchState, Frame);
}
