#include "ChallengerMarkers.h"
#include "GameFramework/HUD.h"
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

void FChallengerMarkers::DrawGround(AHUD& Hud, FVector2D Center, float Scale, int LocalSeat, bool Home) const
{
    if (!Disc) { return; }
    const FLinearColor Tint = SeatColor(LocalSeat,Home);
    const float Width = 2.4f * Scale;
    Hud.DrawTexture(Disc, Center.X - Width*.5f, Center.Y - Width*.5f, Width, Width,
        2.f/324, 2.f/324, 320.f/324, 320.f/324, Tint);
}

float FChallengerMarkers::StatusDiameter(float MatchSeconds)
{
    return 2.12f + .13f * FMath::Sin(MatchSeconds * 7.f);
}

void FChallengerMarkers::DrawStatus(AHUD& Hud, FVector2D Center, float Width, bool Home, bool Healing) const
{
    if (!Ring) { return; }
    Hud.DrawTexture(Ring,Center.X-Width*.5f,Center.Y-Width*.5f,Width,Width,0,0,1,1,Healing ? FLinearColor::Green : TeamColor(Home));
}
