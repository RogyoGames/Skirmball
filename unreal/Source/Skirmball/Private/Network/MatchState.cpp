#include "MatchState.h"

#include "../Match/SportMatch.h"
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
    Frame.Tick = Match.Tick();
    Frame.Home = Match.Score(0);
    Frame.Away = Match.Score(1);
    Frame.Carrier = Match.Ball().Carrier;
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
        Gesture.LastThrow = static_cast<uint16>(Player.GestureTick);
        Gesture.LastShot = static_cast<uint16>(Player.WeaponTick);
        Gesture.Kind = Match.Tick() - Player.GestureTick < 120 ? Player.Gesture : 0;
        Gesture.Power = Player.GesturePower;
        Gesture.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Player.ThrowDirection.Y, Player.ThrowDirection.X) * (256.f/(2.f*PI))));
        Gesture.Effects = (Player.Focus > 33 ? 1 : 0) | (Player.ShieldSeconds > 0 ? 2 : 0) | (Player.BoostSeconds > 0 ? 4 : 0)
            | (Player.WeaponTick && Match.Tick() - Player.WeaponTick < 90 ? 8 : 0);
        Frame.Status[I] = Player.Health;
        Frame.Equipment[I] = static_cast<uint8>(Player.Kit.Active());
        Frame.Velocities[I] = Centimeters(Player.Velocity);
        Frame.Heading[I] = FMath::RoundToInt(FMath::Atan2(Player.Facing.Y, Player.Facing.X) * 10000.f);
        Frame.Pose[I] = (Player.bAdvancedByDash ? 1 : 0) | (Player.Velocity.LengthSquared() > .2f ? 2 : 0) | (Player.bInLocker ? 4 : 0);
    }
    Frame.Robots.SetNum(Match.Fleet().Count());
    Frame.RobotViews.SetNum(Match.Fleet().Count());
    for (int I = 0; I < Match.Fleet().Count(); ++I)
    {
        const auto& Robot = Match.Fleet().Unit(I);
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
}

void AMatchState::SetReceipt(int Seat, uint32 Sequence)
{
    if (Frame.Receipts.Num() <= Seat) { Frame.Receipts.SetNumZeroed(Seat + 1); }
    Frame.Receipts[Seat] = Sequence;
}

void AMatchState::OnRep_Frame()
{
    const double Now = FPlatformTime::Seconds();
    for (int I = 0; I < Frame.Players.Num() && I < 8; ++I)
    {
        const FVector2D At(Frame.Players[I]);
        const bool bTeleported = FVector2D::DistSquared(LastConfirmed[I], At) > 400.f * 400.f;
        PreviousPositions[I] = PreviousTick && !bTeleported ? LastConfirmed[I] : At;
        LastConfirmed[I] = At;
    }
    InterpolationSeconds = PreviousTick ? FMath::Clamp((Frame.Tick - PreviousTick) / 60.0, 1.0 / 60.0, .1) : 1.0 / 60.0;
    ReceivedAt = Now;
    PreviousTick = Frame.Tick;
}

FVector2D AMatchState::SmoothedPlayer(int Seat) const
{
    const FVector2D Confirmed(Frame.Players[Seat]);
    if (HasAuthority() || PreviousTick == 0) { return Confirmed; }
    const double Alpha = FMath::Clamp((FPlatformTime::Seconds() - ReceivedAt) / InterpolationSeconds, 0.0, 1.0);
    return FMath::Lerp(PreviousPositions[Seat], Confirmed, Alpha);
}

void AMatchState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMatchState, Frame);
}
