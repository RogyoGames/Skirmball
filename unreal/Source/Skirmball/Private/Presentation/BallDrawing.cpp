#include "BallDrawing.h"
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

void FBallDrawing::Draw(AHUD &Hud, const FMatchView& MatchView, const Skirmball::FSportMatch* LocalMatch, FVector2D Origin, float Scale, float Fraction) const
{
    const auto& Frame = MatchView.From;
    const auto& Ball = MatchView.Ball.State;
    const auto Sample = LocalMatch ? LocalMatch->SampleLocalBall(Fraction) : Skirmball::FBall{};
    const auto* Local = LocalMatch ? &Sample : nullptr;
    const bool Waiting = LocalMatch ? LocalMatch->WaitingForKickoff() : Ball.bWaiting;
    if (!Shell || !Disc || (Local ? Local->Carrier : Ball.Carrier) >= 0 || Frame.bFinished || Waiting)
    {
        return;
    }
    const auto Blit = [&](UTexture2D *Art, FVector2D Position, FVector2D Size, float Degrees, FLinearColor Color) {
        const FVector2D Corner = Origin + FVector2D(Position.X, -Position.Y) * Scale - Size * (Scale * .5);
        Hud.DrawTexture(Art, Corner.X, Corner.Y, Size.X * Scale, Size.Y * Scale, 0, 0, 1, 1, Color, BLEND_Translucent,
                        1, false, -Degrees, FVector2D(.5, .5));
    };
    const float Height = Local ? Local->Height : MatchView.BallHeight();
    const FVector2D Ground = Local ? FVector2D(Local->Position.X,Local->Position.Y) : MatchView.BallPosition();
    const bool Flying = Local ? Local->FlightSeconds > 0 : Ball.Flight != 0;
    const float Bearing = Local ? (Local->Velocity.LengthSquared() > .04f ? FMath::RadiansToDegrees(FMath::Atan2(Local->Velocity.Y, Local->Velocity.X)) : 17.f) : Ball.Bearing * .01f;
    const auto Kind = Local ? Local->FlightKind : Ball.Flight;
    const float ShellDegrees = Local ? FMath::RadiansToDegrees(Local->OrientationRadians) : MatchView.BallDegrees();
    const float Rise = Kind == Skirmball::Through || Kind == Skirmball::Clear ? 0.f : Height * .16f;
    const FVector2D Center = Ground + FVector2D(0, Rise);
    Blit(Disc, Ground + FVector2D(.045 + .24 * Height, -.09 - .48 * Height), {.68, .39}, 0,
         FLinearColor(.07, .15, .16, .72));
    if (Flying)
    {
        const float Angle = FMath::DegreesToRadians(Bearing);
        const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
        for (int I = 0; I < 5; ++I)
        {
            Blit(Disc, Center - Direction * (.54 + .24 * I), {.62 - I * .07, .084 - I * .01}, Bearing,
                 FLinearColor(.89, .92, .86, .64 - I * .11));
        }
    }
    const double Size = .96 + Height * .045;
    Blit(Shell, Center, {Size, Size * Shell->GetSizeY() / Shell->GetSizeX()},
         ShellDegrees, FLinearColor::White);
}
