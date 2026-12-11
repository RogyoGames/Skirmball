#include "StadiumDrawing.h"
#include "StadiumLight.h"
#include "SpriteViewport.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "Misc/Paths.h"
#include "ChallengerMarkers.h"
#include "../Match/SportCourt.h"
#include "../Match/SportMatch.h"
#include "../Network/MatchState.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/GCObject.h"

FLinearColor FStadiumDrawing::RestartColor(const FMatchFrame& Frame)
{
    if (Frame.bFinished)
    {
        const float Pulse = .16f + .12f * FMath::Cos((Frame.Tick - Frame.FinishedAtTick) * (3.6f / 60.f));
        return FMath::Lerp(FChallengerMarkers::TeamColor(Frame.Home > Frame.Away), FLinearColor::White, Pulse);
    }
    const FLinearColor Neutral(1.f,.92f,.69f);
    if (Frame.RestartTeam < 0 || (Frame.bWaitingForKickoff && Frame.RestartStepsLeft > 150)) { return Neutral; }
    const float T = FMath::Clamp(1.f-Frame.PriorityStepsLeft/120.f, 0.f, 1.f);
    const float Strength = Frame.bWaitingForKickoff ? 1.f : .5f+.5f*FMath::Cos(2.f*PI*(1.5f*T+T*T));
    return FMath::Lerp(Neutral,FChallengerMarkers::TeamColor(Frame.RestartTeam==0),Strength);
}

void FStadiumDrawing::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    for (int I = 0; I < 6; ++I)
    {
        Doors.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("Door%d.png"), I)));
        Approaches.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("Approach%d.png"), I)));
        Shutters.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("DoorFront%d.png"), I)));
    }
    for (int Team = 0; Team < 2; ++Team)
    {
        LockerSignals.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("LockerSignal%d.png"), Team)));
    }
    FString Timing;
    TSharedPtr<FJsonObject> Clip;
    if (FFileHelper::LoadFileToString(Timing, *(Root / TEXT("LockerSignalClip.json"))) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Timing), Clip) && Clip.IsValid())
    {
        SignalGrid = FIntPoint(Clip->GetIntegerField(TEXT("_columns")), Clip->GetIntegerField(TEXT("_rows")));
        IntroSamples = Clip->GetIntegerField(TEXT("_introFrames"));
        LoopSamples = Clip->GetIntegerField(TEXT("_loopFrames"));
        SignalHz = Clip->GetNumberField(TEXT("_framesPerSecond"));
        FadeIn = Clip->GetNumberField(TEXT("_fadeInSeconds"));
        FadeOut = Clip->GetNumberField(TEXT("_fadeOutSeconds"));
    }
    ensureMsgf(LoopSamples > 0 && SignalGrid.X * SignalGrid.Y >= IntroSamples + LoopSamples &&
               SignalHz > 0 && FadeIn > 0 && FadeOut > 0, TEXT("Invalid locker signal timing"));
    for (int I = 0; I < 9; ++I)
    {
        Nets.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("Goal%d.png"), I)));
    }
    Lift = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Kickoff.png"));
    RestartCircle = FImageUtils::ImportFileAsTexture2D(Root / TEXT("RestartCircle.png"));
    RestartLeds = FImageUtils::ImportFileAsTexture2D(Root / TEXT("RestartLeds.png"));
    ReturnChevrons = FImageUtils::ImportFileAsTexture2D(Root / TEXT("ReturnChevrons.png"));
}

void FStadiumDrawing::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObjects(Doors);
    Collector.AddReferencedObjects(Nets);
    Collector.AddReferencedObject(Lift);
    Collector.AddReferencedObject(RestartCircle);
    Collector.AddReferencedObject(RestartLeds);
    Collector.AddReferencedObject(ReturnChevrons);
    Collector.AddReferencedObjects(Approaches);
    Collector.AddReferencedObjects(Shutters);
    Collector.AddReferencedObjects(LockerSignals);
}

namespace
{
void DrawAtlas(UCanvas& Canvas, FVector2D Center, float Scale, UTexture2D* Atlas, FIntPoint Grid, int FrameIndex,
               FVector2D At, FVector2D Size, FVector2D Pivot, float Angle = 0.f, bool Mirror = false, FLinearColor Tint = FLinearColor::White)
{
    if (!Atlas) { return; }
    const FVector2D Corner = Center + FVector2D(At.X, -At.Y) * Scale - Size * Pivot * Scale;
    if (!Skirmball::ShouldDrawSprite(Canvas, Corner, Size * Scale, Pivot, Angle)) { return; }
    const double U = ((FrameIndex % Grid.X) + (Mirror ? 1 : 0)) / double(Grid.X);
    Canvas.K2_DrawTexture(Atlas, Corner, Size * Scale, {U, (FrameIndex / Grid.X) / double(Grid.Y)},
        {(Mirror ? -1.f : 1.f) / Grid.X, 1.f / Grid.Y}, Tint, BLEND_Translucent, Angle, Pivot);
}

void DrawReturnPropulsors(UCanvas& Canvas, FVector2D Centre, float Scale, bool bOpen, UTexture2D* Chevrons)
{
    using Skirmball::FPoint;
    using Skirmball::FSportCourt;
    const float DrawingScale = Scale / FSportCourt::ReturnPropulsorUnitsPerMetre;
    const FLinearColor Seam(FColor(49, 88, 85));
    const FLinearColor Plate(FColor(69, 110, 105));
    const FColor TeamTrim[] = {{86, 199, 209}, {228, 99, 89}};
    const FColor LitLens[] = {{167, 221, 214}, {241, 169, 152}};
    const FColor DarkLens[] = {{83, 144, 140}, {116, 121, 112}};
    const FColor DarkTrim[] = {{78, 136, 133}, {112, 112, 104}};
    const FColor LitBed[] = {{64, 111, 109}, {78, 101, 97}};
    constexpr FPoint Bed[] = {{-9.5f, -5}, {5, -5}, {9.5f, -1.5f}, {9.5f, 1.5f}, {5, 5}, {-9.5f, 5}};
    FCanvasTriangleItem Batch(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
    Batch.BlendMode = SE_BLEND_Translucent;
    Batch.TriangleList.Reset(4 * 26);
    for (int Team = 0; Team < 2; ++Team)
    {
        const float FacingScale = FSportCourt::ReturnPropulsorDirection(Team) * DrawingScale;
        const FLinearColor Trim(bOpen ? TeamTrim[Team] : DarkTrim[Team]);
        const FLinearColor Recess(bOpen ? LitBed[Team] : FColor(61, 101, 98));
        for (int Lane = 0; Lane < 2; ++Lane)
        {
            const FPoint Pad = FSportCourt::ReturnPropulsorCentre(Team, Lane);
            const FVector2D Origin = Centre + FVector2D(Pad.X, -Pad.Y) * Scale;
            const auto Place = [&](FPoint Point)
            {
                return Origin + FVector2D(Point.X, -Point.Y) * FacingScale;
            };
            const auto Fill = [&](TConstArrayView<FPoint> Points, FLinearColor Colour, float Inset = 1.f)
            {
                for (int Index = 1; Index + 1 < Points.Num(); ++Index)
                {
                    auto& Triangle = Batch.TriangleList.AddDefaulted_GetRef();
                    Triangle.V0_Pos = Place(Points[0] * Inset);
                    Triangle.V1_Pos = Place(Points[Index] * Inset);
                    Triangle.V2_Pos = Place(Points[Index + 1] * Inset);
                    Triangle.V0_Color = Triangle.V1_Color = Triangle.V2_Color = Colour;
                }
            };
            Fill(FSportCourt::ReturnPropulsorOutline, Seam);
            Fill(FSportCourt::ReturnPropulsorOutline, Plate, .93f);
            Fill(Bed, Recess);
            for (float Side : {-1.f, 1.f})
            {
                const float Y = Side * 5.8f;
                const FPoint Rail[] = {{-8.5f, Y - .375f}, {4.4f, Y - .375f}, {4.4f, Y + .375f}, {-8.5f, Y + .375f}};
                Fill(Rail, Trim);
            }
            constexpr FPoint Stop[] = {{6.125f, -1.55f}, {7.275f, -1.55f}, {7.275f, 1.55f}, {6.125f, 1.55f}};
            Fill(Stop, Trim);
        }
    }
    Canvas.DrawItem(Batch);

    const FVector2D Size = FVector2D(24, 14) / FSportCourt::ReturnPropulsorUnitsPerMetre;
    for (int Team = 0; Team < 2; ++Team)
    {
        const FLinearColor Lens(bOpen ? LitLens[Team] : DarkLens[Team]);
        for (int Lane = 0; Lane < 2; ++Lane)
        {
            const FPoint Pad = FSportCourt::ReturnPropulsorCentre(Team, Lane);
            DrawAtlas(Canvas, Centre, Scale, Chevrons, {1, 1}, 0, {Pad.X, Pad.Y}, Size, {.5, .5}, 0.f,
                      FSportCourt::ReturnPropulsorDirection(Team) < 0.f, Lens);
        }
    }
}

void DrawDoorLayer(UCanvas& Canvas, FVector2D Center, float Scale, UTexture2D* Atlas, int GateIndex, int Frame, bool Approach, FLinearColor Tint)
{
    const auto Gate = Skirmball::FSportCourt::Gate(GateIndex);
    const auto Direction = Skirmball::FSportCourt::Inward(GateIndex);
    const float Angle = -FMath::RadiansToDegrees(FMath::Atan2(Direction.X, -Direction.Y));
    const int Columns = Approach && GateIndex >= 4 ? 1 : 8;
    const FVector2D Size(68. / 9, Approach ? 64. / 9 : 130. / 9);
    DrawAtlas(Canvas, Center, Scale, Atlas, {Columns, 1}, Columns == 1 ? 0 : Frame,
        {Gate.X, Gate.Y}, Size, {.5, Approach ? 0. : 86. / 130}, Angle, false, Tint);
}
}

void FStadiumDrawing::DrawFleetShutters(UCanvas& Canvas, FVector2D Center, float Scale) const
{
    for (int Gate = 0; Gate < 4; ++Gate)
    {
        DrawShutter(Canvas, Center, Scale, Gate);
    }
}

void FStadiumDrawing::DrawLockerShutters(UCanvas& Canvas, FVector2D Center, float Scale) const
{
    for (int I = 4; I < Shutters.Num(); ++I)
    {
        DrawShutter(Canvas, Center, Scale, I);
    }
}

void FStadiumDrawing::DrawShutter(UCanvas& Canvas, FVector2D Origin, float Scale, int Gate) const
{
    DrawDoorLayer(Canvas, Origin, Scale, Shutters[Gate], Gate, FMath::RoundHalfToEven(Open[Gate] * 7), false, Tint);
}

void FStadiumDrawing::DrawLockerGate(UCanvas& Canvas, FVector2D Origin, float Scale, int Team) const
{
    DrawGate(Canvas, Origin, Scale, Team + 4, nullptr);
}

void FStadiumDrawing::DrawGate(UCanvas& Canvas, FVector2D Origin, float Scale, int Gate, FStadiumLight* Light) const
{
    const int Frame = FMath::RoundHalfToEven(Open[Gate] * 7);
    DrawDoorLayer(Canvas, Origin, Scale, Approaches[Gate], Gate, Frame, true, Tint);
    if (Gate >= 4) { DrawLockerSignal(Canvas, Origin, Scale, Gate - 4); }
    else if (Light) { Light->DrawApproachLamps(Canvas, Origin, Scale, Gate, Open[Gate]); }
    DrawDoorLayer(Canvas, Origin, Scale, Doors[Gate], Gate, Frame, false, Tint);
}

void FStadiumDrawing::DrawLockerSignal(UCanvas& Canvas, FVector2D Origin, float Scale, int Team) const
{
    if (SignalOpacity <= 0.f || SignalGrid.X <= 0 || SignalGrid.Y <= 0) { return; }
    const auto Gate = Skirmball::FSportCourt::Gate(4 + Team), Direction = Skirmball::FSportCourt::Inward(4 + Team);
    const float Angle = -FMath::RadiansToDegrees(FMath::Atan2(Direction.X, -Direction.Y));
    DrawAtlas(Canvas, Origin, Scale, LockerSignals[WinningTeam >= 0 ? WinningTeam : Team], SignalGrid, CurrentSample,
              {Gate.X, Gate.Y}, {52. / 9., 56. / 9.}, {.5, 2. / 56.}, Angle, false, {Tint.R, Tint.G, Tint.B, SignalOpacity});
}

void FStadiumDrawing::Draw(UCanvas& Canvas, const FMatchFrame &Frame, FVector2D Center, float Scale, float Delta,
                           const Skirmball::FSportMatch* Local, float Age, float StockAge, float FinishAge, FStadiumLight& Light)
{
    Tint = Light.FloorTint();
    const float Hold = FMath::Max(0.f, 1.4f - (Age - FinishAge));
    const float Victory = Frame.bFinished ? FMath::SmoothStep(0.f, .9f, FinishAge - Hold) : 0.f;
    WinningTeam = Victory > 0.f ? (Frame.Home > Frame.Away ? 0 : 1) : -1;
    const int32 Sample = FMath::FloorToInt(FMath::Max(0.f, Victory > 0.f ? FinishAge : StockAge) * SignalHz);
    CurrentSample = Sample < IntroSamples ? Sample : IntroSamples + (Sample - IntroSamples) % FMath::Max(1, LoopSamples);
    SignalOpacity = FMath::Max(Victory, StockAge < 4.f ? FMath::SmoothStep(0.f, FadeIn, StockAge)
                                                        : 1.f - FMath::SmoothStep(0.f, FadeOut, StockAge - 4.f));
    for (int I = 0; I < Doors.Num(); ++I)
    {
        const bool DoorOpen = Local ? Local->DoorOpen(I) : (Frame.GateMask & (1u << I)) != 0;
        Open[I] = FMath::FInterpConstantTo(Open[I], DoorOpen ? 1.f : 0.f, Delta, 3.1f);
        DrawGate(Canvas, Center, Scale, I, &Light);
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
        DrawAtlas(Canvas, Center, Scale, Nets[Lane], {8, 8}, React ? FMath::Clamp(1 + FMath::FloorToInt(Age * 30.f), 1, 63) : 0, {I == 0 ? -32. : 32., 0},
             {44. / 9, 76. / 9}, {I == 0 ? 37. / 44 : 7. / 44, .5}, 0, I == 0);
    }
    const float DeliveryAge = 1.25f - (Local ? Local->RestartSeconds() : Frame.RestartStepsLeft / 120.f);
    const bool Delivering = Frame.bWaitingForKickoff && DeliveryAge >= 0.f && !Frame.bFinished;
    if (Delivering)
    {
        DrawAtlas(Canvas, Center, Scale, Lift, {8, 4}, FMath::Clamp(FMath::FloorToInt(DeliveryAge * 31.f / 1.25f), 0, 31),
            {}, {4, 4}, {.5, .5});
    }
    const int Team = Frame.RestartTeam;
    const bool HasPriority = Team >= 0 && (Delivering || !Frame.bWaitingForKickoff) && !Frame.bFinished;
    DrawReturnPropulsors(Canvas, Center, Scale, Local ? Local->ReturnPropulsorsOpen() : Frame.bReturnPropulsorsOpen,
                         ReturnChevrons);
    const FLinearColor LedColor = RestartColor(Frame);
    if (Delivering || HasPriority)
    {
        const double Width = 2. * FMath::CeilToDouble(Skirmball::FSportCourt::RestartRadius() * 9. + 4.) / 9.;
        DrawAtlas(Canvas, Center, Scale, RestartCircle, {3, 1}, 0, {}, {Width, Width}, {.5, .5});
        if (HasPriority)
        {
            const float Left = Frame.PriorityStepsLeft / 120.f;
            const float T = FMath::Clamp(1.f - Left, 0.f, 1.f);
            const float Strength = Delivering ? 1.f : .5f + .5f * FMath::Cos(2.f * PI * (1.5f * T + T * T));
            DrawAtlas(Canvas, Center, Scale, RestartCircle, {3, 1}, Team + 1, {}, {Width, Width}, {.5, .5}, 0.f, false, {1, 1, 1, Strength});
        }
    }
    if (Delivering || Frame.bFinished || (!Frame.bWaitingForKickoff && (Frame.LastScorer >= 0 || Frame.CampExitPhase)))
    {
        DrawAtlas(Canvas, Center, Scale, RestartLeds, {1, 1}, 0, {}, {4, 4}, {.5, .5}, 0.f, false, LedColor);
    }
}
