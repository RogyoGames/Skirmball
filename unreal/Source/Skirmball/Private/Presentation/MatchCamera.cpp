#include "MatchCamera.h"
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Misc/CommandLine.h"

void FMatchCamera::Update(UGameInstance *Game, const FMatchView& MatchView, FVector2D Screen, float Seconds)
{
    const auto& Frame = MatchView.From;
    if (!Game || Screen.X <= 0 || Screen.Y <= 0)
    {
        return;
    }
    Occupied[0] = Occupied[1] = false;
    const auto* Mode = Game->GetWorld()->GetAuthGameMode<AArenaGameMode>();
    const auto* Match = Mode ? &Mode->GetMatch() : nullptr;
    const bool bStandalone = Match && Game->GetWorld()->GetNetMode() == NM_Standalone;
    const float StepFraction = bStandalone ? Mode->LocalPresentationFraction() : 1.f;
    const float Age = bStandalone ? Match->GoalAge() - (1.f - StepFraction) * Skirmball::FSportMatch::RuleSeconds
                            : float((MatchView.Tick - Frame.LastGoal) / 60.);
    const bool bRestart = Frame.LastScorer >= 0 && Age < 3.25f && !Frame.bFinished;
    const float ToCenter = bRestart ? FMath::SmoothStep(0.f, 1.f, (Age - 1.f) / .95f) : 0.f;
    const auto Position = bStandalone ? Match->SampleLocalBall(StepFraction).Position : Match ? Match->Ball().Position : Skirmball::FPoint{};
    const auto BallAt = Match ? FVector2D(Position.X, Position.Y) : MatchView.BallPosition();
    const auto PlayerAt = [&](int Seat)
    {
        if (!Match)
        {
            const auto Pose = MatchView.Player(Seat);
            return FVector2D(Pose.Position.X, Pose.Position.Y);
        }
        Skirmball::FChallengerPose Pose;
        float Time;
        if (bStandalone && Mode->SampleLocalChallenger(Seat, Pose, Time)) { return FVector2D(Pose.Position.X, Pose.Position.Y); }
        const auto At = Match->Player(Seat).Position;
        return FVector2D(At.X, At.Y);
    };
    const FVector2D Ball = BallAt * (1 - ToCenter);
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
        Skirmball::FChallengerPose Predicted;
        const FVector2D At = !Match && Player->PredictLocalPose(Predicted)
            ? FVector2D(Predicted.Position.X, Predicted.Position.Y) : PlayerAt(Seat);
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
    bOverview |= Mode && Mode->LocalPhase() == ELocalMatchPhase::Preparation;
    if (Match && Mode->IsExhibition() && !bOverview && ToCenter <= 0)
    {
        double Nearest = TNumericLimits<double>::Max();
        FVector2D Interest = Ball;
        for (int I=0; I<Match->NumPlayers(); ++I)
        {
            const auto& Player = Match->Player(I);
            if (Player.IsDown() || Player.bInLocker) { continue; }
            const FVector2D At = PlayerAt(I);
            const double Distance = FVector2D::DistSquared(At,Ball);
            if (Distance < Nearest) { Nearest = Distance; Interest = At; }
        }
        Low = {FMath::Min(Low.X, Interest.X), FMath::Min(Low.Y, Interest.Y)};
        High = {FMath::Max(High.X, Interest.X), FMath::Max(High.Y, Interest.Y)};
    }
    const FVector2D Center = bOverview ? FVector2D::ZeroVector : (Low + High) * .5;
    const double Target =
        bOverview ? FMath::Max(83.333333 * .505, 101.333333 * .505 / Aspect)
                  : FMath::Clamp(FMath::Max((High.Y - Low.Y) * .5 + 6., ((High.X - Low.X) * .5 + 9.) / Aspect), 8.,
                                 83.333333 * .52);
    const double Blend = 1. - FMath::Exp(-5. * Seconds);
    TargetCenter = FMath::Lerp(TargetCenter, Center, Blend);
    HalfHeight = FMath::Lerp(double(HalfHeight), Target, Blend);
    const FVector2D Margin(HalfHeight*Aspect + 3.5, HalfHeight + 3.5);
    FieldBounds = FBox2D(TargetCenter - Margin, TargetCenter + Margin);
    PixelsPerMeter = Height / (2. * HalfHeight);
    ScreenOrigin =
        FVector2D(Screen.X * Fraction * .5, Height * .5) - FVector2D(TargetCenter.X, -TargetCenter.Y) * PixelsPerMeter;
}

FVector2D FMatchCamera::ScreenToCourt(FVector2D Pixel) const
{
    const FVector2D Position = (Pixel - ScreenOrigin) / PixelsPerMeter;
    return {Position.X, -Position.Y};
}
