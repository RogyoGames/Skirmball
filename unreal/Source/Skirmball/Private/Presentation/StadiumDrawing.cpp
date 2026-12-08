#include "StadiumDrawing.h"
#include "../Match/SportCourt.h"
#include "../Match/SportMatch.h"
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

void FStadiumDrawing::Draw(AHUD &Hud, const FMatchFrame &Frame, FVector2D Center, float Scale, float Delta, const Skirmball::FSportMatch* Local, float Age)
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
        const bool DoorOpen = Local ? Local->DoorOpen(I) : (Frame.GateMask & (1u << I)) != 0;
        Open[I] = FMath::FInterpConstantTo(Open[I], DoorOpen ? 1.f : 0.f, Delta, 3.1f);
        const float Time = Local ? Local->ElapsedSeconds() : Frame.Tick / 60.f;
        const int BlinkRow = I >= 4 && FMath::Fmod(Time, 30.f) < 4.f && FMath::Fmod(Time, 1.f) < .7f ? 40 : 0;
        Blit(Doors[I], {8, 10}, BlinkRow + FMath::RoundToInt(Open[I] * 39), {Gate.X, Gate.Y}, {68. / 9, 130. / 9},
             {.5, 86. / 130}, Angle, false);
    }
    for (int I = 0; I < 4; ++I)
    {
        const auto At = Skirmball::FSportCourt::Hatch(I);
        HatchTravel[I] = FMath::FInterpConstantTo(HatchTravel[I], HatchRequested[I] ? 1.f : 0.f, Delta, 2.5f);
        Blit(Hatch, {8, 7}, FMath::RoundToInt(HatchTravel[I] * 48), {At.X, At.Y}, {4, 4}, {.5, .5}, 0, false);
    }
    const float GoalY = Local ? Local->GoalHeightOnCourt() : Frame.GoalY * .01f;
    for (int I = 0; I < 2; ++I)
    {
        const bool React = Frame.LastScorer >= 0 && Frame.LastScorer != I && Age < 2.1f;
        const int Lane = FMath::Clamp(4 + FMath::RoundHalfToEven(-GoalY * 1.5f), 0, 8);
        if (!Nets.IsValidIndex(Lane))
        {
            continue;
        }
        Blit(Nets[Lane], {16, 16}, React ? FMath::Clamp(1 + FMath::FloorToInt(Age * 120.f), 1, 252) : 0, {I == 0 ? -32. : 32., 0},
             {44. / 9, 76. / 9}, {I == 0 ? 37. / 44 : 7. / 44, .5}, 0, I == 0);
    }
    if (Frame.LastScorer >= 0 && Age >= 2.f && Age < 3.25f && !Frame.bFinished)
    {
        Blit(Lift, {16, 10}, FMath::Clamp(FMath::FloorToInt((Age - 2.f) * 120.f), 0, 149), {}, {4, 4}, {.5, .5}, 0, false);
    }
    else
    {
        Blit(Hatch, {8, 7}, 0, {}, {4, 4}, {.5, .5}, 0, false);
    }
}
