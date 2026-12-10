#include "LockerDrawing.h"
#include "Misc/Paths.h"
#include "TextureResource.h"
#include "ChallengerMarkers.h"
#include "ChallengerDrawing.h"
#include "MatchCamera.h"
#include "StadiumDrawing.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "../Match/LockerRoom.h"
#include "../Network/MatchState.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "UObject/GCObject.h"

void FLockerDrawing::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    for (int Size : {2, 4})
    {
        for (int Team = 0; Team < 2; ++Team)
        {
            Rooms.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("Locker%d%d.png"), Size, Team)));
        }
    }
    Terminal = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Console.png"));
}

void FLockerDrawing::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObjects(Rooms);
    Collector.AddReferencedObject(Terminal);
    for (auto& Target : RoomTargets) { Collector.AddReferencedObject(Target); }
}

void FLockerDrawing::DrawOnPitch(AHUD& Hud, const FMatchCamera& Camera, const FMatchFrame& Frame, UTexture2D* CapacityIcons) const
{
    if (!Camera.FieldVisible()) { return; }
    for (int Team = 0; Team < 2; ++Team)
    {
        const int Size = Team == 0 ? Frame.HomeSize : Frame.Players.Num() - Frame.HomeSize;
        if (Size <= 0) { continue; }
        const Skirmball::FLockerRoom Layout(Size, Team);
        const auto WorldCentre = Layout.Centre();
        const double Scale = Camera.Scale();
        const FVector2D Center = Camera.Origin() + FVector2D(WorldCentre.X, -WorldCentre.Y) * Scale;
        // Bound the rotated plate before submitting its consoles, labels and stock icons.
        const double Radius = .5 * FMath::Sqrt(FMath::Square(Layout.Width()) + FMath::Square(Layout.Height()));
        const FVector2D At(WorldCentre.X, WorldCentre.Y), Extent(Radius, Radius);
        if (!Camera.ShowsOnPitch(FBox2D(At - Extent, At + Extent))) { continue; }
        DrawRoom(Hud, Frame, Layout, Team, Center, Scale, CapacityIcons);
    }
}

void FLockerDrawing::DrawRoom(AHUD& Hud, const FMatchFrame& Frame, const Skirmball::FLockerRoom& Layout, int Team,
                              FVector2D Center, double Scale, UTexture2D* CapacityIcons) const
{
    const int Size = Team == 0 ? Frame.HomeSize : Frame.Players.Num() - Frame.HomeSize;
    const auto WorldCentre = Layout.Centre();
    const auto Axis = Layout.ToWorld({1, 0}) - Layout.ToWorld({});
    const double Width = Layout.Width() * Scale, Height = Layout.Height() * Scale;
    const double Yaw = -FMath::RadiansToDegrees(FMath::Atan2(Axis.Y, Axis.X));
    const FVector2D Corner = Center - FVector2D(Width, Height) * .5;
    auto Project = [&](float X, float Y) { return Center + FVector2D(X - WorldCentre.X, WorldCentre.Y - Y) * Scale; };
    const int Plate = (Size > 2 ? 2 : 0) + Team;
    if (Rooms.IsValidIndex(Plate) && Rooms[Plate])
    {
        Hud.DrawTexture(Rooms[Plate], Corner.X, Corner.Y, Width, Height, 0, 0, 1, 1,
                        FLinearColor::White, BLEND_Translucent, 1.f, false, Yaw, FVector2D(.5, .5));
    }
    for (int I = 0; I < Size * 2; ++I)
    {
        const auto Place = Layout.Station(I);
        const auto P = Project(Place.X, Place.Y);
        const int Offer = static_cast<int>(Skirmball::FLockerRoom::OfferAt(Frame.StockCycle, I));
        const bool Sold = ((Team == 0 ? Frame.SoldHome : Frame.SoldAway) & (1u << I)) != 0;
        if (Terminal)
        {
            Hud.DrawTexture(Terminal, P.X - Scale * .97, P.Y - Scale * .97, Scale * 1.94, Scale * 1.94, 0, 0, 1, 1,
                            Sold ? FLinearColor::Gray : FLinearColor::White);
        }
        if (!Sold && CapacityIcons)
        {
            const double IconWidth = .98 * Scale, IconHeight = IconWidth * (224. / 320.);
            Hud.DrawTexture(CapacityIcons, P.X - IconWidth * .5, P.Y - Scale * .21 - IconHeight * .5, IconWidth, IconHeight,
                            (Offer % 5) / 5.f, (Offer / 5) / 2.f, .2f, .5f);
        }
        const FString Label = Sold ? TEXT("VENDU") : FString::Printf(TEXT("J%d · %d"), I / 2 + 1,
            Skirmball::FLoadout::Price(static_cast<Skirmball::ECapacity>(Offer)));
        const float TextScale = Scale * .024f;
        float LabelWidth, LabelHeight;
        Hud.GetTextSize(Label, LabelWidth, LabelHeight, nullptr, TextScale);
        Hud.DrawText(Label, FChallengerMarkers::TeamColor(Team == 0), P.X - LabelWidth * .5,
                     P.Y + Scale * .34 - LabelHeight * .5, nullptr, TextScale);
    }
}

namespace
{
void CompositeRoom(UCanvas& Canvas, const Skirmball::FBroadcastCell& Cell, FVector2D Size, UTextureRenderTarget2D& Target)
{
    FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, Target.GetResource());
    Item.BlendMode = SE_BLEND_Opaque;
    Item.TriangleList.Reset(Cell.Count - 2);
    const auto Pixel = [&](int I) { return FVector2D(Cell.Corners[I].X, 1. - Cell.Corners[I].Y) * Size.Y; };
    const FVector2D TextureSize(Target.SizeX, Target.SizeY);
    for (int I = 1; I + 1 < Cell.Count; ++I)
    {
        auto& Triangle = Item.TriangleList.AddDefaulted_GetRef();
        Triangle.V0_Pos = Pixel(0); Triangle.V1_Pos = Pixel(I); Triangle.V2_Pos = Pixel(I + 1);
        Triangle.V0_UV = Triangle.V0_Pos / TextureSize;
        Triangle.V1_UV = Triangle.V1_Pos / TextureSize;
        Triangle.V2_UV = Triangle.V2_Pos / TextureSize;
        Triangle.V0_Color = Triangle.V1_Color = Triangle.V2_Color = FLinearColor::White;
    }
    Canvas.DrawItem(Item);
}

void DrawSeams(AHUD& Hud, const FMatchCamera& Camera)
{
    const FVector2D Size = Camera.Viewport();
    const float Aspect = Size.X / Size.Y;
    const auto Normalized = [&](Skirmball::FPoint V) { return FVector2D(V.X, 1. - V.Y) * Size.Y; };
    const FLinearColor Ink(FColor(16, 26, 28));
    for (int Team = 0; Team < 2; ++Team)
    {
        const auto& Cell = Camera.RoomCell(Team);
        if (!Camera.FieldVisible() && Team == 1) { continue; } // The two rooms share one edge.
        for (int I = 0; I < Cell.Count; ++I)
        {
            const auto A = Cell.Corners[I], B = Cell.Corners[(I + 1) % Cell.Count];
            if (FMath::IsNearlyEqual(A.X, B.X) || FMath::IsNearlyEqual(A.Y, B.Y)) { continue; }
            const auto Start = Normalized(A), End = Normalized(B);
            const float Distance = 10.f * FMath::Sqrt(FMath::Square(.43f * Aspect) + FMath::Square(.28f)) * (Camera.FieldVisible() ? 1.f : 2.f);
            const float Width = 7.f * (1.f - FMath::Exp(-.7f * Distance)) * .85f;
            Hud.DrawLine(Start.X, Start.Y, End.X, End.Y, Ink, Width);
        }
    }
}
}

void FLockerDrawing::DrawPartitions(AHUD& Hud, UCanvas& Main, UCanvas* Debug, const FMatchCamera& Camera, const FMatchFrame& Frame,
                                    const TArray<TObjectPtr<UTexture2D>>& Players, UTexture2D* CapacityIcons,
                                    TConstArrayView<FVector2D> Positions, const FStadiumDrawing& Stadium, const FChallengerMarkers& Markers,
                                    TConstArrayView<int> LocalSlots, TConstArrayView<float> Recovery, float StatusDiameter)
{
    const FVector2D Size = Camera.Viewport();
    const int Width = FMath::CeilToInt(Size.X), Height = FMath::CeilToInt(Size.Y);
    for (int Team = 0; Team < 2; ++Team)
    {
        const auto& Cell = Camera.RoomCell(Team);
        if (Cell.Count < 3) { continue; }
        auto& Target = RoomTargets[Team];
        if (!Target || Target->SizeX != Width || Target->SizeY != Height)
        {
            Target = UKismetRenderingLibrary::CreateRenderTarget2D(&Hud, Width, Height, RTF_RGBA8_SRGB);
        }
        if (!Target) { continue; }
        UCanvas* Indoor = nullptr;
        FVector2D TargetSize;
        FDrawToRenderTargetContext Context;
        UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(&Hud, Target, Indoor, TargetSize, Context);
        if (!Indoor) { continue; }
        Hud.SetCanvas(Indoor, nullptr);
        const int Base = Team ? Frame.HomeSize : 0;
        const int Count = Team ? Frame.Players.Num() - Base : Frame.HomeSize;
        const Skirmball::FLockerRoom Layout(Count, Team);
        const double Scale = Camera.RoomScale(Team);
        const auto Origin = Camera.RoomOrigin(Team);
        const auto Project = [&](double X, double Y) { return Origin + FVector2D(X, -Y) * Scale; };
        FBox2D Bounds(ForceInit);
        for (int I = 0; I < Cell.Count; ++I)
        {
            Bounds += FVector2D(Cell.Corners[I].X, 1. - Cell.Corners[I].Y) * Size.Y;
        }
        Bounds = Bounds.ExpandBy(2.);
        Hud.DrawRect(FLinearColor::Black, Bounds.Min.X, Bounds.Min.Y, Bounds.GetSize().X, Bounds.GetSize().Y);
        const auto Centre = Layout.Centre();
        DrawRoom(Hud, Frame, Layout, Team, Project(Centre.X, Centre.Y), Scale, CapacityIcons);
        Stadium.DrawLockerGate(*Indoor, Origin, Scale, Team);
        TArray<FChallengerGroundMarker, TInlineAllocator<4>> GroundMarkers;
        for (int Seat = Base; Seat < Base + Count; ++Seat)
        {
            if ((Frame.Pose[Seat] & 4) && Frame.Status[Seat])
            {
                GroundMarkers.Add({Project(Positions[Seat].X, Positions[Seat].Y), LocalSlots[Seat], Team == 0, Recovery[Seat]});
            }
        }
        Markers.DrawGround(*Indoor, Scale, GroundMarkers);
        const double Side = FChallengerDrawing::Side / FChallengerDrawing::PixelsPerMeter * Scale;
        for (int Seat = Base; Seat < Base + Count; ++Seat)
        {
            if (!(Frame.Pose[Seat] & 4) || !Players.IsValidIndex(Seat) || !Players[Seat]) { continue; }
            const auto Corner = Project(Positions[Seat].X, Positions[Seat].Y) - FVector2D(Side, Side) * .5;
            Hud.DrawTexture(Players[Seat], Corner.X, Corner.Y, Side, Side, 0, 1, 1, -1);
        }
        for (int Seat = Base; Seat < Base + Count; ++Seat)
        {
            if ((Frame.Pose[Seat] & 4) && (Frame.Pose[Seat] & 32))
            {
                Markers.DrawCoverRing(Hud, Project(Positions[Seat].X, Positions[Seat].Y), StatusDiameter * Scale, Team == 0);
            }
        }
        Stadium.DrawShutter(*Indoor, Origin, Scale, Team + 4);
        Hud.SetCanvas(&Main, Debug);
        UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(&Hud, Context);
        CompositeRoom(Main, Cell, Size, *Target);
    }
    DrawSeams(Hud, Camera);
}
