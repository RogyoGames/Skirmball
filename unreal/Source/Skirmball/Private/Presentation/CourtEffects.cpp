#include "CourtEffects.h"
#include "../Network/RemoteMatchHistory.h"
#include "../Match/SportMatch.h"
#include "GameFramework/HUD.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "RenderUtils.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "UObject/GCObject.h"

namespace
{
struct FEffectFrame
{
    int Page;
    float U, V, UW, VH, Width, Height, OffsetX, OffsetY, End;
};
struct FEffectClip
{
    const TCHAR *Name;
    int First, Count;
};
namespace EffectArt
{
#include "CourtEffectFrames.inl"
}

FVector2D Screen(Skirmball::FPoint P, FVector2D Origin, float Scale)
{
    return Origin + FVector2D(P.X, -P.Y) * Scale;
}
} // namespace

void FCourtEffects::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    for (const auto *File : EffectArt::PageFiles)
    {
        Pages.Add(FImageUtils::ImportFileAsTexture2D(Root / TEXT("Effects") / File));
    }
    for (int I = 0; I < UE_ARRAY_COUNT(EffectArt::Clips); ++I)
    {
        ClipByName.Add(FName(EffectArt::Clips[I].Name), I);
    }
    Disc = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Disc.png"));
    Ring = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Ring.png"));
}

void FCourtEffects::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObjects(Pages);
    Collector.AddReferencedObject(Disc);
    Collector.AddReferencedObject(Ring);
}

void FCourtEffects::DrawFrame(AHUD &Hud, FName Name, float Age, FVector2D At, float Angle, FVector2D Size,
                              FLinearColor Tint) const
{
    const int *Index = ClipByName.Find(Name);
    if (!Index)
    {
        return;
    }
    const auto &Clip = EffectArt::Clips[*Index];
    int I = 0;
    while (I + 1 < Clip.Count && Age >= EffectArt::Frames[Clip.First + I].End)
    {
        ++I;
    }
    const auto &F = EffectArt::Frames[Clip.First + I];
    if (!Pages[F.Page])
    {
        return;
    }
    const FVector2D Extent = Size * FVector2D(F.Width, F.Height);
    const FVector2D Offset = (Size * FVector2D(F.OffsetX, -F.OffsetY)).GetRotated(Angle);
    const FVector2D Corner = At + Offset - Extent * .5;
    Hud.DrawTexture(Pages[F.Page], Corner.X, Corner.Y, Extent.X, Extent.Y, F.U, F.V, F.UW, F.VH, Tint,
                    BLEND_Translucent, 1, false, Angle, {.5, .5});
}

void FCourtEffects::DrawGround(AHUD &Hud, const Skirmball::FSportMatch &Match, FVector2D Origin, float Scale, float Fraction) const
{
    const auto Stamp = [&](UTexture2D *Art, Skirmball::FPoint Point, float Width, float Height, FLinearColor Color) {
        if (!Art)
        {
            return;
        }
        const auto At = Screen(Point, Origin, Scale);
        Hud.DrawTexture(Art, At.X - Width * Scale * .5, At.Y - Height * Scale * .5, Width * Scale, Height * Scale, 0, 0,
                        1, 1, Color);
    };
    for (int I = 0; I < Match.Fleet().DirtCount(); ++I)
    {
        Stamp(Disc, Match.Fleet().Dirt(I), 1.3f, .95f, {.07f, .12f, .13f, .64f});
    }
    for (int I = 0; I < Match.NumWarnings(); ++I)
    {
        const auto &Warn = Match.Warning(I);
        const float Age = FMath::Max(0.f, Warn.Duration - Warn.Delay - (1.f - Fraction) * Skirmball::FSportMatch::RuleSeconds);
        Stamp(Ring, Warn.Center, Warn.Radius * 2, Warn.Radius * 2, {1, .31f, .16f, .6f + .35f * FMath::Sin(Age * 27)});
    }
}

void FCourtEffects::DrawDash(UCanvas &Canvas, FVector2D At, FVector2D Heading, float Distance, float Scale)
{
    if (Distance <= .001f || Heading.IsNearlyZero())
    {
        return;
    }
    const FVector2D Dir = Heading.GetSafeNormal(), Normal(Dir.Y, -Dir.X);
    FCanvasTriangleItem Batch(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
    Batch.BlendMode = SE_BLEND_Translucent;
    Batch.TriangleList.Reset(12);
    auto Band = [&](FVector2D A, FVector2D B, FVector2D HalfWidth, FLinearColor From, FLinearColor To) {
        auto Add = [&](FVector2D P, FVector2D Q, FVector2D R, FLinearColor C1, FLinearColor C2, FLinearColor C3) {
            auto &Tri = Batch.TriangleList.AddDefaulted_GetRef();
            Tri.V0_Pos = P;
            Tri.V1_Pos = Q;
            Tri.V2_Pos = R;
            Tri.V0_Color = C1;
            Tri.V1_Color = C2;
            Tri.V2_Color = C3;
        };
        Add(A - HalfWidth, A + HalfWidth, B - HalfWidth, From, From, To);
        Add(B - HalfWidth, A + HalfWidth, B + HalfWidth, To, From, To);
    };
    for (int I = -1; I <= 1; ++I)
    {
        const auto Tip = At + Normal * (.27f * Scale * I);
        const auto Tail = Tip - Dir * ((Distance - FMath::Min(Distance * .55f, (I + 1) * .27f)) * Scale);
        const auto Middle = FMath::Lerp(Tail, Tip, .58);
        const auto HalfWidth = Normal * ((I == 0 ? .1125f : I < 0 ? .06975f : .054f) * Scale * .5f);
        const float Alpha = .85f * (I == 0 ? .91f : I < 0 ? .82f : .75f);
        const FLinearColor C1(.937f, .843f, .624f, .35f * Alpha), C2(.925f, .835f, .624f, Alpha),
            C3(1, .949f, .776f, Alpha);
        Band(Tail, Middle, HalfWidth, C1, C2);
        Band(Middle, Tip, HalfWidth, C2, C3);
    }
    Canvas.DrawItem(Batch);
}

void FCourtEffects::DrawCombat(AHUD &Hud, const Skirmball::FSportMatch &Match, const FVector2D (&Players)[8],
                               FVector2D Origin, float Scale, float Fraction) const
{
    using namespace Skirmball;
    const float Behind = (1.f - Fraction) * FSportMatch::RuleSeconds;
    const float VisualTime = Match.ElapsedSeconds() - Behind;
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        const auto &P = Match.Player(I);
        const auto Kit = P.Kit.Active();
        if (P.bInLocker || P.IsDown() || P.WeaponAge - Behind >= .088f ||
            (Kit != ECapacity::Rifle && Kit != ECapacity::Pistol && Kit != ECapacity::Grenade &&
             Kit != ECapacity::Sniper))
        {
            continue;
        }
        DrawMuzzle(Hud, Origin + FVector2D(Players[I].X, -Players[I].Y) * Scale, {P.Sight.X, P.Sight.Y}, Scale, P.WeaponAge - Behind);
    }
    for (int I = 0; I < Match.NumShots(); ++I)
    {
        const auto &Shot = Match.Projectile(I);
        DrawShot(Hud, Screen(Shot.PreviousPosition.InterpolateTo(Shot.Position, Fraction), Origin, Scale), Scale,
                 Shot.Team, Shot.Style, FMath::RadiansToDegrees(FMath::Atan2(Shot.Velocity.X, Shot.Velocity.Y)),
                 VisualTime - Shot.BornSeconds, Shot.Radius);
    }
    for (int I = 0; I < Match.NumEffects(); ++I)
    {
        const auto &E = Match.Effect(I);
        const auto At = Screen(E.Position, Origin, Scale);
        const float Age = FMath::Max(0.f, VisualTime - E.BornSeconds);
        DrawImpact(Hud, At, Scale, E.Kind != 0, E.Value, E.Radius, Age);
    }
}

void FCourtEffects::DrawShot(AHUD& Hud, FVector2D At, float Scale, int Team, int Style, float Angle, float Age, float Radius) const
{
    static const FName ShotNames[] = {TEXT("rifle"),       TEXT("grenade"),        TEXT("sniper"),
                                      TEXT("hostile-red"), TEXT("hostile-violet"), TEXT("drone"),
                                      TEXT("pistol"),      TEXT("reflection"),     TEXT("turret")};
    const bool Sphere = Team < 0 && Style != 1;
    if (Team >= 0 && (Style == 3 || Style == 4)) { Style = 7; }
    if (Style < 0 || Style >= UE_ARRAY_COUNT(ShotNames)) { return; }
    DrawFrame(Hud, ShotNames[Style], Sphere || Style == 1 ? 0.f : FMath::Max(0.f, Age), At, Sphere ? 0.f : Angle,
              FVector2D(Scale, Scale) * (Sphere ? Radius * 3.1 : 1.), FLinearColor::White);
}

void FCourtEffects::DrawMuzzle(AHUD& Hud, FVector2D At, FVector2D Sight, float Scale, float Age) const
{
    const FVector2D Tip = At + FVector2D(Sight.X, -Sight.Y) * (.98 * Scale);
    const FVector2D Unit(Scale, Scale);
    const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Sight.X, Sight.Y));
    const float Glow = 1.f - FMath::Max(0.f, Age) / .088f;
    DrawFrame(Hud, TEXT("muzzle-light"), 0, Tip, Angle, Unit * 4., {1, 1, 1, Glow * .42f});
    DrawFrame(Hud, TEXT("pressure-front"), 0, Tip, Angle, Unit * FVector2D(.9, 1.35), {1, 1, 1, Glow});
}

void FCourtEffects::DrawImpact(AHUD& Hud, FVector2D At, float Scale, bool Blast, int Value, float Radius, float Age) const
{
    const FVector2D Unit(Scale, Scale);
    if (Blast)
    {
        DrawFrame(Hud, TEXT("blast"), Age, At, 0, Unit * (Radius / 3.2f), FLinearColor::White);
        return;
    }
    const TCHAR *Kind = Value == 0 ? TEXT("blocked") : Value >= 3 ? TEXT("critical") : TEXT("normal");
    if (Age < (Value == 0 ? .14f : Value >= 3 ? .18f : .16f))
    {
        DrawFrame(Hud, Kind, Age, At, 0, Unit, FLinearColor::White);
    }
    const float Time = FMath::Clamp(Age / .52f, 0.f, 1.f), Rise = Time * (2 - Time);
    const FVector2D Size = Unit * (1.18f - .53f * Rise);
    const FLinearColor Tint(1, 1, 1, FMath::Clamp(FMath::Min(Age / .028f, (1 - Time) / .42f), 0.f, 1.f));
    const auto Label = At + FVector2D(147. / 128 + .09, -.09 - 1.935 * Rise) * Scale;
    if (Value >= 3)
    {
        DrawFrame(Hud, TEXT("label-plate-small"), 0, Label, 0, Size, Tint);
    }
    const FName Digit(*FString::Printf(TEXT("label-%s-%d"), Kind, Value));
    DrawFrame(Hud, Digit, 0, Label, 0, Size, Tint);
}

void FCourtEffects::DrawCombat(AHUD& Hud, const FMatchView& View, const FVector2D (&Players)[8], FVector2D Origin, float Scale) const
{
    using Skirmball::ECapacity;
    const auto& Frame = View.From;
    for (int I = 0; I < Frame.Players.Num(); ++I)
    {
        const auto& G = Frame.Gestures[I];
        const float Age = View.Age(G.LastShot);
        const auto Kit = static_cast<ECapacity>(Frame.Equipment[I]);
        if ((Frame.Pose[I] & 4) || (G.Effects & 64) || !(G.Effects & 8) || Age >= .088f ||
            (Kit != ECapacity::Rifle && Kit != ECapacity::Pistol && Kit != ECapacity::Grenade && Kit != ECapacity::Sniper)) { continue; }
        const auto Sight = View.Player(I).Sight;
        DrawMuzzle(Hud, Origin + FVector2D(Players[I].X, -Players[I].Y) * Scale, {Sight.X, Sight.Y}, Scale, Age);
    }
    for (int I = 0; I < Frame.ShotViews.Num(); ++I)
    {
        const auto& Shot = Frame.ShotViews[I];
        const auto P = View.ShotPosition(I);
        DrawShot(Hud, Origin + FVector2D(P.X, -P.Y) * Scale, Scale, Shot.Team, Shot.Style,
                 90.f - Shot.Direction * (360.f / 256.f), View.Age(Shot.Born), Shot.Radius * .01f);
    }
    for (const auto& Cue : Frame.Cues)
    {
        if (Cue.Kind == FCourtCue::Impact || Cue.Kind == FCourtCue::Blast)
        {
            DrawImpact(Hud, Origin + FVector2D(Cue.At.X, -Cue.At.Y) * (.01 * Scale), Scale,
                       Cue.Kind == FCourtCue::Blast, Cue.Value, Cue.Radius * .01f, FMath::Max(0.f, View.Age(Cue.Born)));
        }
    }
}

void FCourtEffects::DrawGround(AHUD& Hud, const FMatchView& View, FVector2D Origin, float Scale) const
{
    for (const auto& Cue : View.From.Cues)
    {
        const bool Wreck = Cue.Kind == FCourtCue::Wreck;
        if (!Wreck && Cue.Kind != FCourtCue::Warning) { continue; }
        auto* Art = Wreck ? Disc.Get() : Ring.Get();
        if (!Art) { continue; }
        const FVector2D At = Origin + FVector2D(Cue.At.X, -Cue.At.Y) * (.01 * Scale);
        const FVector2D Size = Wreck ? FVector2D(1.3, .95) * Scale : FVector2D(1,1) * (Cue.Radius * .02 * Scale);
        const FLinearColor Tint = Wreck ? FLinearColor(.07f,.12f,.13f,.64f)
            : FLinearColor(1,.31f,.16f,.6f + .35f * FMath::Sin(View.Age(Cue.Born) * 27.f));
        Hud.DrawTexture(Art, At.X - Size.X * .5, At.Y - Size.Y * .5, Size.X, Size.Y, 0, 0, 1, 1, Tint);
    }
}
