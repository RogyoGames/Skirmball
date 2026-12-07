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

void FBallDrawing::Draw(AHUD &Hud, const FMatchFrame &Frame, FVector2D Origin, float Scale) const
{
    if (!Shell || !Disc || Frame.Carrier >= 0 || Frame.Home >= 3 || Frame.Away >= 3 ||
        (Frame.LastScorer >= 0 && Frame.Tick - Frame.LastGoal < 195))
    {
        return;
    }
    const auto Blit = [&](UTexture2D *Art, FVector2D Position, FVector2D Size, float Degrees, FLinearColor Color) {
        const FVector2D Corner = Origin + FVector2D(Position.X, -Position.Y) * Scale - Size * (Scale * .5);
        Hud.DrawTexture(Art, Corner.X, Corner.Y, Size.X * Scale, Size.Y * Scale, 0, 0, 1, 1, Color, BLEND_Translucent,
                        1, false, -Degrees, FVector2D(.5, .5));
    };
    const float Height = Frame.BallHeight * .01f;
    const FVector2D Ground = FVector2D(Frame.Ball) * .01;
    const bool Flying = Frame.BallFlight != 0;
    const float Bearing = Frame.BallBearing * .01f;
    const auto Kind = Frame.BallFlight;
    const float Spin = Kind == Skirmball::Shot ? 4.5f : Kind == Skirmball::Through ? 2.8f : 1.9f;
    const float Age = Flying ? static_cast<uint16>(Frame.Tick - Frame.BallLaunchTick) / 60.f : 0.f;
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
         Bearing + FMath::RadiansToDegrees(Spin * Age), FLinearColor::White);
}
