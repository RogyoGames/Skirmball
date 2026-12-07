#include "StadiumDrawing.h"
#include "../Match/SportCourt.h"
#include "../Network/MatchState.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "UObject/GCObject.h"

void FStadiumDrawing::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    for (int I = 0; I < 6; ++I)
    {
        Doors.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("Door%d.png"), I)));
    }
    for (int I = 0; I < 9; ++I)
    {
        Nets.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("Goal%d.png"), I)));
    }
    Hatch = FImageUtils::ImportFileAsTexture2D(Root / TEXT("EquipmentLift.png"));
    Lift = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Kickoff.png"));
}

void FStadiumDrawing::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObjects(Doors);
    Collector.AddReferencedObjects(Nets);
    Collector.AddReferencedObject(Lift);
    Collector.AddReferencedObject(Hatch);
}

void FStadiumDrawing::Draw(AHUD &Hud, const FMatchFrame &Frame, FVector2D Center, float Scale, float Delta)
{
    auto Blit = [&](UTexture2D *Atlas, FIntPoint Grid, int FrameIndex, FVector2D At, FVector2D Size, FVector2D Pivot,
                    float Angle, bool Mirror) {
        if (!Atlas)
        {
            return;
        }
        const FVector2D Corn = Center + FVector2D(At.X, -At.Y) * Scale - Size * Pivot * Scale;
        const double U = ((FrameIndex % Grid.X) + (Mirror ? 1 : 0)) / double(Grid.X);
        Hud.DrawTexture(Atlas, Corn.X, Corn.Y, Size.X * Scale, Size.Y * Scale, U,
                        (FrameIndex / Grid.X) / double(Grid.Y), (Mirror ? -1.f : 1.f) / Grid.X, 1.f / Grid.Y,
                        FLinearColor::White, BLEND_Translucent, 1.f, false, Angle, Pivot);
    };
    for (int I = 0; I < Doors.Num(); ++I)
    {
        const auto Gate = Skirmball::FSportCourt::Gate(I);
        const auto Direction = Skirmball::FSportCourt::Inward(I);
        const float Angle = -FMath::RadiansToDegrees(FMath::Atan2(Direction.X, -Direction.Y));
        Open[I] = FMath::FInterpConstantTo(Open[I], (Frame.GateMask & (1u << I)) ? 1.f : 0.f, Delta, 3.1f);
        const int BlinkRow = I >= 4 && Frame.Tick % 1800 < 240 && Frame.Tick % 60 < 42 ? 8 : 0;
        Blit(Doors[I], {8, 2}, BlinkRow + FMath::RoundToInt(Open[I] * 7), {Gate.X, Gate.Y}, {68. / 9, 130. / 9},
             {.5, 86. / 130}, Angle, false);
    }
    for (int I = 0; I < 4; ++I)
    {
        const auto At = Skirmball::FSportCourt::Hatch(I);
        HatchTravel[I] = FMath::FInterpConstantTo(HatchTravel[I], HatchRequested[I] ? 1.f : 0.f, Delta, 2.5f);
        Blit(Hatch, {8, 2}, FMath::RoundToInt(HatchTravel[I] * 15), {At.X, At.Y}, {4, 4}, {.5, .5}, 0, false);
    }
    const uint32 Elapsed = Frame.Tick - Frame.LastGoal;
    for (int I = 0; I < 2; ++I)
    {
        const bool React = Frame.LastScorer >= 0 && Frame.LastScorer != I && Elapsed < 126;
        const int Lane = FMath::Clamp(4 - FMath::RoundToInt(Frame.GoalY * .015f), 0, 8);
        if (!Nets.IsValidIndex(Lane))
        {
            continue;
        }
        Blit(Nets[Lane], {8, 8}, React ? FMath::Clamp(1 + int(Elapsed) / 2, 1, 63) : 0, {I == 0 ? -32. : 32., 0},
             {44. / 9, 76. / 9}, {I == 0 ? 37. / 44 : 7. / 44, .5}, 0, I == 0);
    }
    if (Frame.LastScorer >= 0 && Elapsed >= 120 && Elapsed < 195 && Frame.Home < 3 && Frame.Away < 3)
    {
        Blit(Lift, {8, 4}, FMath::Min(31, int(Elapsed - 120) * 31 / 75), {}, {4, 4}, {.5, .5}, 0, false);
    }
    else
    {
        Blit(Hatch, {8, 2}, 0, {}, {4, 4}, {.5, .5}, 0, false);
    }
}
