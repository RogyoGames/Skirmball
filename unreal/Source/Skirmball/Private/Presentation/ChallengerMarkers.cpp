#include "ChallengerMarkers.h"
#include "Misc/Paths.h"
#include "GameFramework/HUD.h"
#include "Engine/Canvas.h"
#if !UE_SERVER
#include "GroundDiscs.h"
#endif
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "UObject/GCObject.h"

FLinearColor FChallengerMarkers::TeamColor(bool Home)
{
    return Home ? FLinearColor(FColor(64,227,235)) : FLinearColor(FColor(255,99,77));
}

FLinearColor FChallengerMarkers::SeatColor(int LocalSlot, bool Home)
{
    static const FColor SeatColors[] = {FColor(29,219,234), FColor(255,199,62), FColor(255,137,180), FColor(118,232,149)};
    if (LocalSlot >= 0 && LocalSlot < UE_ARRAY_COUNT(SeatColors)) { return FLinearColor(SeatColors[LocalSlot]); }
    FLinearColor Color = TeamColor(Home);
    Color.A = .65f;
    return Color;
}

void FChallengerMarkers::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    Disc = FImageUtils::ImportFileAsTexture2D(Root / TEXT("PlayerMarker.png"));
    Ring = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Ring.png"));
}

void FChallengerMarkers::Collect(FReferenceCollector& Collector)
{
    Collector.AddReferencedObject(Disc);
    Collector.AddReferencedObject(Ring);
}

void FChallengerMarkers::DrawRecovery(AHUD& Hud, FVector2D Center, float Scale, float Strength) const
{
    if (!Ring || Strength <= 0.f) { return; }
    const float Diameter = FMath::Lerp(2.8f,1.7f,Strength)*Scale;
    Hud.DrawTexture(Ring,Center.X-Diameter*.5f,Center.Y-Diameter*.5f,Diameter,Diameter,0,0,1,1,FLinearColor(.56f,1.f,.74f,Strength));
}

void FChallengerMarkers::DrawGround(UCanvas& Canvas, float Scale, TConstArrayView<FChallengerGroundMarker> Markers) const
{
#if !UE_SERVER
    if (!Disc || Markers.IsEmpty()) { return; }
    const float Diameter = 2.4f * Scale;
    TArray<Skirmball::FGroundDisc, TInlineAllocator<Skirmball::MaxGroundDiscs>> Layer;
    for (const FChallengerGroundMarker& Marker : Markers)
    {
        const FColor Seat = SeatColor(Marker.LocalSeat, Marker.bHome).ToFColorSRGB();
        const FLinearColor Paint = FMath::Lerp(Seat.ReinterpretAsLinear(), FLinearColor(.73f, 1.f, .82f), Marker.Recovery);
        // The reference sprite stores its linear paint in an eight-bit vertex colour before rendering.
        const FColor Vertex = FLinearColor::FromSRGBColor(Paint.ToFColor(false)).ToFColor(false);
        Layer.Add({Marker.Center, Diameter, FLinearColor::FromSRGBColor(Vertex)});
    }
    if (Skirmball::DrawGroundDiscs(Canvas, *Disc, Layer)) { return; }
    for (const auto& Marker : Layer)
    {
        Canvas.K2_DrawTexture(Disc, Marker.Center - FVector2D(Diameter*.5f), FVector2D(Diameter),
            FVector2D(2.f/324), FVector2D(320.f/324), Marker.Tint, BLEND_Translucent);
    }
#endif
}


float FChallengerMarkers::StatusDiameter(float MatchSeconds)
{
    return 2.12f + .13f * FMath::Sin(MatchSeconds * 7.f);
}

void FChallengerMarkers::DrawCoverRing(AHUD& Hud, FVector2D Center, float Width, bool Home) const
{
    if (!Ring) { return; }
    Hud.DrawTexture(Ring, Center.X - Width*.5f, Center.Y - Width*.5f, Width, Width, 0, 0, 1, 1, TeamColor(Home));
}
