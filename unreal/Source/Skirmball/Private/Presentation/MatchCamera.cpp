#include "MatchCamera.h"
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Misc/CommandLine.h"

void FMatchCamera::Update(UGameInstance *Game, const FMatchFrame &Frame, FVector2D Screen, float Seconds)
{
    if (!Game || Screen.X <= 0 || Screen.Y <= 0)
    {
        return;
    }
    Occupied[0] = Occupied[1] = false;
    const bool bRestart =
        Frame.LastScorer >= 0 && Frame.Tick - Frame.LastGoal < 195 && Frame.Home < 3 && Frame.Away < 3;
    const float ToCenter =
        bRestart ? FMath::SmoothStep(0.f, 1.f, ((Frame.Tick - Frame.LastGoal) / 60.f - 1.f) / .95f) : 0.f;
    const FVector2D Ball = FVector2D(Frame.Ball) * (.01 * (1 - ToCenter));
    FVector2D Low = Ball, High = Ball;
    int Outside = 0;
    for (const ULocalPlayer *Local : Game->GetLocalPlayers())
    {
        const auto *Player = Cast<AMatchController>(Local->PlayerController);
        const int Seat = Player ? Player->GetSeat() : -1;
        if (!Frame.Pose.IsValidIndex(Seat))
        {
            continue;
        }
        if (Frame.Pose[Seat] & 4)
        {
            Occupied[Seat < Frame.HomeSize ? 0 : 1] = true;
            continue;
        }
        ++Outside;
        const FVector2D At = FVector2D(Frame.Players[Seat]) * .01;
        Low = {FMath::Min(Low.X, At.X), FMath::Min(Low.Y, At.Y)};
        High = {FMath::Max(High.X, At.X), FMath::Max(High.Y, At.Y)};
    }
    const int Rooms = int(Occupied[0]) + int(Occupied[1]);
    bField = Outside > 0 || Rooms == 0;
    const double Fraction = Rooms == 0 ? 1.0 : bField ? .65 : 0.0;
    const double Height = Screen.Y * .85;
    double NextX = Screen.X * Fraction;
    for (int Team = 0; Team < 2; ++Team)
    {
        if (!Occupied[Team])
        {
            continue;
        }
        if (bField && Rooms == 2)
        {
            Locker[Team] = FBox2D({NextX, Height * .5 * Team}, {Screen.X, Height * .5 * (Team + 1)});
        }
        else
        {
            const double Width = Screen.X * (1. - Fraction) / Rooms;
            Locker[Team] = FBox2D({NextX, 0}, {NextX + Width, Height});
            NextX += Width;
        }
    }
    if (!bField)
    {
        return;
    }
    const double Aspect = Screen.X * Fraction / Height;
    bool bOverview = FParse::Param(FCommandLine::Get(), TEXT("SkirmballOverview"));
#if !UE_BUILD_SHIPPING && !UE_SERVER
    bOverview |= Frame.Tick<210 && FParse::Param(FCommandLine::Get(),TEXT("SkirmballCircleReview"));
#endif
    const auto* Mode = Game->GetWorld()->GetAuthGameMode<AArenaGameMode>();
    bOverview |= Mode && (Mode->LocalPhase() == ELocalMatchPhase::Preparation || Mode->IsExhibition());
    const FVector2D Center = bOverview ? FVector2D::ZeroVector : (Low + High) * .5;
    const double Target =
        bOverview ? FMath::Max(83.333333 * .505, 101.333333 * .505 / Aspect)
                  : FMath::Clamp(FMath::Max((High.Y - Low.Y) * .5 + 6., ((High.X - Low.X) * .5 + 9.) / Aspect), 8.,
                                 83.333333 * .52);
    const double Blend = 1. - FMath::Exp(-5. * Seconds);
    TargetCenter = FMath::Lerp(TargetCenter, Center, Blend);
    HalfHeight = FMath::Lerp(double(HalfHeight), Target, Blend);
    PixelsPerMeter = Height / (2. * HalfHeight);
    ScreenOrigin =
        FVector2D(Screen.X * Fraction * .5, Height * .5) - FVector2D(TargetCenter.X, -TargetCenter.Y) * PixelsPerMeter;
}

FVector2D FMatchCamera::ScreenToCourt(FVector2D Pixel) const
{
    const FVector2D Position = (Pixel - ScreenOrigin) / PixelsPerMeter;
    return {Position.X, -Position.Y};
}
