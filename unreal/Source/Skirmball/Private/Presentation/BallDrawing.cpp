#include "BallDrawing.h"
#include "Misc/Paths.h"
#include "../Match/SportMatch.h"
#include "../Network/MatchState.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "UObject/GCObject.h"

void FBallDrawing::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    Shell = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Ball.png"));
    Disc = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Disc.png"));
}

void FBallDrawing::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObject(Shell);
    Collector.AddReferencedObject(Disc);
}

namespace
{
float ProjectedRise(uint8 Kind, float Height)
{
    if (Kind == Skirmball::Through || Kind == Skirmball::Clear) { return 0.f; }
    return Height * (Kind == Skirmball::FBall::Ejection ? .48f : .16f);
}
}

void FBallDrawing::Sample(const FMatchView& View, const Skirmball::FSportMatch* LocalMatch, FVector2D ScreenOrigin, float CourtScale, float Fraction)
{
    Origin = ScreenOrigin;
    Scale = CourtScale;
    const auto& Frame = View.From;
    const auto& Ball = View.Ball.State;
    ExitProgress = 1.f;
    if (Frame.CampExitPhase == 2)
    {
        const auto* Exit = LocalMatch ? &LocalMatch->LastCampExit() : nullptr;
        const float Age = Exit ? LocalMatch->ElapsedSeconds() - Exit->Time : View.Age(Frame.CampExitTick);
        ExitProgress = FMath::Clamp(Age / .28f, 0.f, 1.f);
        ExitHeight = Exit ? Exit->Height : Frame.CampExitHeight * .01f;
        ExitYaw = Exit ? Exit->Yaw : Frame.CampExitYaw * .0001f;
        const FVector2D Point = Exit ? FVector2D(Exit->Position.X, Exit->Position.Y) : FVector2D(Frame.CampExitAt) * .01;
        ExitCenter = Point + FVector2D(0, ProjectedRise(Exit ? Exit->FlightKind : Frame.CampExitFlight, ExitHeight));
    }

    const auto Sampled = LocalMatch ? LocalMatch->SampleLocalBall(Fraction) : Skirmball::FBall{};
    const auto* Local = LocalMatch ? &Sampled : nullptr;
    bVisible = !Frame.bFinished && (Local ? Local->Carrier < 0 && !LocalMatch->WaitingForKickoff() : Ball.Carrier < 0 && !Ball.bWaiting);
    if (!bVisible) { return; }
    Height = Local ? Local->Height : View.BallHeight();
    Ground = Local ? FVector2D(Local->Position.X, Local->Position.Y) : View.BallPosition();
    Center = Ground + FVector2D(0, ProjectedRise(Local ? Local->FlightKind : Ball.Flight, Height));
    bFlying = Local ? Local->FlightSeconds > 0 : Ball.Flight != 0;
    Bearing = Local ? FMath::RadiansToDegrees(FMath::Atan2(Local->Velocity.Y, Local->Velocity.X)) : Ball.Bearing * .01f;
    ShellDegrees = Local ? FMath::RadiansToDegrees(Local->OrientationRadians) : View.BallDegrees();
}

void FBallDrawing::Blit(AHUD& Hud, UTexture2D* Art, FVector2D Position, FVector2D Size, float Degrees, FLinearColor Color) const
{
    const FVector2D Corner = Origin + FVector2D(Position.X, -Position.Y) * Scale - Size * (Scale * .5);
    Hud.DrawTexture(Art, Corner.X, Corner.Y, Size.X * Scale, Size.Y * Scale, 0, 0, 1, 1, Color,
                    BLEND_Translucent, 1, false, -Degrees, FVector2D(.5, .5));
}

void FBallDrawing::DrawShadow(AHUD& Hud) const
{
    if (!bVisible || !Disc) { return; }
    Blit(Hud, Disc, Ground + FVector2D(.045 + .24 * Height, -.09 - .48 * Height), {.68, .39}, 0, {.07, .15, .16, .72});
}

void FBallDrawing::DrawSlipstream(AHUD& Hud) const
{
    if (!bVisible || !bFlying || !Disc) { return; }
    const float Angle = FMath::DegreesToRadians(Bearing);
    const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
    for (int I = 0; I < 5; ++I)
    {
        Blit(Hud, Disc, Center - Direction * (.54 + .24 * I), {.62 - I * .07, .084 - I * .01}, Bearing,
             {.89f, .92f, .86f, .64f - I * .11f});
    }
}

void FBallDrawing::DrawShell(AHUD& Hud) const
{
    if (bVisible && Shell)
    {
        const double Size = .96 + Height * .045;
        Blit(Hud, Shell, Center, {Size, Size * Shell->GetSizeY() / Shell->GetSizeX()}, ShellDegrees, FLinearColor::White);
    }
    if (ExitProgress < 1.f && Shell && Disc) { DrawCampBreak(Hud); }
}

void FBallDrawing::DrawCampBreak(AHUD& Hud) const
{
    if (ExitProgress < .45f)
    {
        const double Width = (.96f + ExitHeight * .045f) * (1.f - FMath::SmoothStep(0.f, 1.f, ExitProgress / .45f));
        Blit(Hud, Shell, ExitCenter, {Width, Width * Shell->GetSizeY() / Shell->GetSizeX()}, FMath::RadiansToDegrees(ExitYaw), FLinearColor::White);
    }
    const float Spread = 1.f - FMath::Square(1.f - ExitProgress);
    for (int I = 0; I < 6; ++I)
    {
        const float Angle = ExitYaw + I * PI / 3.f;
        const FVector2D Axis(FMath::Cos(Angle), FMath::Sin(Angle));
        Blit(Hud, Disc, ExitCenter + Axis * (.18f + Spread * (.60f + .13f * (I % 3))), FVector2D(.27, .12) * (1.f - ExitProgress),
             FMath::RadiansToDegrees(Angle), {1.f, I % 2 == 0 ? .8f : .65f, .34f, 1.f - ExitProgress * ExitProgress});
    }
}
