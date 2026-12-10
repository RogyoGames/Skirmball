#include "CourtEffects.h"
#include "SpriteSheetLoader.h"
#include "Misc/Paths.h"
#include "GlobalRenderResources.h"
#include "CombatFieldDrawing.h"
#include "../Network/RemoteMatchHistory.h"
#include "../Match/SportMatch.h"
#include "../Match/WeaponDefinition.h"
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

void FCourtEffects::Load(FCombatFieldDrawing& Field)
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    TArray<FString> Paths;
    for (const auto* File : EffectArt::PageFiles) { Paths.Add(Root / TEXT("Effects") / File); }
    Skirmball::LoadSpriteSheets(Paths, Pages);
    for (UTexture2D* Page : Pages) { Field.Register(Page); }
    for (int I = 0; I < UE_ARRAY_COUNT(EffectArt::Clips); ++I)
    {
        ClipByName.Add(FName(EffectArt::Clips[I].Name), I);
    }
    const TCHAR* Types[] = {TEXT("normal"), TEXT("critical"), TEXT("blocked")};
    for (int Type = 0; Type < UE_ARRAY_COUNT(Types); ++Type)
    {
        for (int Digit = 0; Digit < 10; ++Digit)
        {
            LabelGlyphs[Type][Digit] = FName(*FString::Printf(TEXT("label-%s-%d"), Types[Type], Digit));
        }
    }
    Soot = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Soot.png"));
    Ring = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Ring.png"));
    Field.Register(Ring);
    Projectiles.Load(Field);
}

void FCourtEffects::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObjects(Pages);
    Collector.AddReferencedObject(Soot);
    Collector.AddReferencedObject(Ring);
    Projectiles.Collect(Collector);
}

void FCourtEffects::DrawFrame(AHUD &Hud, FName Name, float Age, FVector2D At, float Angle, FVector2D Size,
                              FLinearColor Tint, const FCombatFieldView* Field) const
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
    if (Field)
    {
        Field->Sprite(Pages[F.Page], Corner, Extent, {F.U, F.V}, {F.UW, F.VH}, Angle, Tint);
        return;
    }
    Hud.DrawTexture(Pages[F.Page], Corner.X, Corner.Y, Extent.X, Extent.Y, F.U, F.V, F.UW, F.VH, Tint,
                    BLEND_Translucent, 1, false, Angle, {.5, .5});
}

void FCourtEffects::DrawFlightShadow(AHUD& Hud, FVector2D Ground, float Scale) const
{
    static const FName Shadow(TEXT("flight-shadow"));
    DrawFrame(Hud, Shadow, 0.f, Ground, 0.f, FVector2D(.36f * Scale), FLinearColor(1.f, 1.f, 1.f, .35f));
}

void FCourtEffects::DrawThrownDevice(AHUD& Hud, FVector2D Ground, float Scale, bool Mobile, float Flight) const
{
    const FVector2D Air = Ground - FVector2D(0., 1.08f * FMath::Sin(PI * Flight) * Scale);
    const FVector2D Density(Scale);
    if (Mobile)
    {
        static const FName Folded(TEXT("folded-drone"));
        DrawFrame(Hud, Folded, 0.f, Air, Flight * 180.f, Density, FLinearColor::White);
        return;
    }
    static const FName Base(TEXT("turret-base-0")), Head(TEXT("turret-head-0"));
    DrawFrame(Hud, Base, 0.f, Air, 0.f, Density, FLinearColor::White);
    DrawFrame(Hud, Head, 0.f, Air, FMath::RadiansToDegrees(Flight * 8.f), Density, FLinearColor::White);
}

void FCourtEffects::DrawWreck(AHUD& Hud, const Skirmball::FWreckStyle& Style, FVector2D At, float Scale, float Age, float Cleaning) const
{
    if (!Soot) { return; }
    const auto Size = FVector2D(Style.Size.X, Style.Size.Y) * Scale;
    const auto Corner = At - Size * .5;
    const float Opacity = Style.Opacity * FMath::Clamp(Age / .22f, 0.f, 1.f) * (1.f - FMath::SmoothStep(.12f, .56f, Cleaning));
    Hud.DrawTexture(Soot, Corner.X, Corner.Y, Size.X, Size.Y, (Style.Stamp % 6) / 6.f, (Style.Stamp / 6) / 6.f,
                    1.f/6, 1.f/6, FLinearColor(1,1,1,Opacity), BLEND_Translucent, 1.f, false, -FMath::RadiansToDegrees(Style.Turn), {.5,.5});
}

void FCourtEffects::DrawWarning(const FCombatFieldView& Field, FVector2D At, float Scale, float Radius, float Age) const
{
    if (!Ring) { return; }
    const float Size = 2.f * Radius * Scale / .91f;
    static const FLinearColor Red(FColor(199, 87, 77));
    Field.Sprite(Ring, At - FVector2D(Size, Size) * .5, {Size, Size}, {0, 0}, {1, 1}, 0.f,
                 Red.CopyWithNewOpacity(.61f + .19f * FMath::Sin(Age * 27.f)));
}

void FCourtEffects::DrawGround(AHUD& Hud, const FCombatFieldView& Field, const Skirmball::FSportMatch& Match, FVector2D Origin, float Scale, float Fraction) const
{
    const float Behind = (1.f - Fraction) * Skirmball::FSportMatch::RuleSeconds;
    for (int I = 0; I < Match.Fleet().DirtCount(); ++I)
    {
        const auto& Mark = Match.Fleet().Dirt(I);
        DrawWreck(Hud, Mark.Style, Screen(Mark.Position, Origin, Scale), Scale, Match.ElapsedSeconds() - Mark.Created - Behind, Mark.Cleaning);
    }
    for (int I = 0; I < Match.NumShots(); ++I)
    {
        const auto& Shot = Match.Projectile(I);
        if (Shot.Style != 1) { continue; }
        DrawWarning(Field, Screen(Shot.Landing, Origin, Scale), Scale, 3.8f, FMath::Max(0.f, Shot.Age - Behind));
        DrawFlightShadow(Hud, Screen(Shot.PreviousPosition.InterpolateTo(Shot.Position, Fraction), Origin, Scale), Scale);
    }
    for (int I = 0; I < Match.NumWarnings(); ++I)
    {
        const auto& Warning = Match.Warning(I);
        DrawWarning(Field, Screen(Warning.Center, Origin, Scale), Scale, Warning.Radius, FMath::Max(0.f, Warning.Duration - Warning.Delay - Behind));
    }
}

void FCourtEffects::DrawBoundaryWave(AHUD& Hud, FVector2D Start, FVector2D End, float Remaining, FLinearColor Team, float Scale)
{
    if (Remaining <= 0.f || Start.Equals(End, .001)) { return; }
    const auto Normal = (End - Start).GetSafeNormal();
    const FVector2D Side(Normal.Y, -Normal.X);
    const float Strength = FMath::SmoothStep(0.f, 1.f, Remaining / .14f);
    for (int Wave = 0; Wave < 2; ++Wave)
    {
        const float Radius = (.55f + (1.f - Strength) * (2.5f - .8f * Wave)) * Scale;
        auto Tint = FMath::Lerp(Team, FLinearColor::White, .65f - .3f * Wave);
        Tint.A = Strength * (1.f - .35f * Wave);
        const float Width = (.14f - .04f * Wave) * Strength * Scale;
        FVector2D Previous = FVector2D::ZeroVector;
        for (int I = 0; I < 15; ++I)
        {
            const float Angle = (I / 14.f - .5f) * 2.45f;
            const auto Point = Start + (Normal * FMath::Cos(Angle) + Side * FMath::Sin(Angle)) * Radius;
            if (I > 0) { Hud.DrawLine(Previous.X, Previous.Y, Point.X, Point.Y, Tint, Width); }
            Previous = Point;
        }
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

void FCourtEffects::DrawProjectiles(const FCombatFieldView& Field, const Skirmball::FSportMatch& Match,
                                    FVector2D Origin, float Scale, float Fraction) const
{
    using namespace Skirmball;
    const float Behind = (1.f - Fraction) * FSportMatch::RuleSeconds;
    const float VisualTime = Match.ElapsedSeconds() - Behind;
    for (int I = 0; I < Match.NumShots(); ++I)
    {
        const auto &Shot = Match.Projectile(I);
        Projectiles.Draw(Field, Screen(Shot.PreviousPosition.InterpolateTo(Shot.Position, Fraction), Origin, Scale), Scale,
                 Shot.Team, Shot.Style, FMath::RadiansToDegrees(FMath::Atan2(Shot.Velocity.X, Shot.Velocity.Y)),
                 VisualTime - Shot.BornSeconds, Shot.Radius, Shot.Life);
    }
    for (const auto& Shot : Match.ExpiringShots())
    {
        const float Fade = 1.f - FMath::SmoothStep(0.f, 1.f, (Shot.Age - Behind - Shot.Life) / FSportMatch::ProjectileFadeSeconds);
        Projectiles.Draw(Field, Screen(Shot.PreviousPosition.InterpolateTo(Shot.Position, Fraction), Origin, Scale), Scale,
            Shot.Team, Shot.Style, FMath::RadiansToDegrees(FMath::Atan2(Shot.Velocity.X, Shot.Velocity.Y)),
            VisualTime - Shot.BornSeconds, Shot.Radius, Shot.Life, Fade);
    }
}

void FCourtEffects::DrawSurfaceContact(AHUD& Hud, FVector2D At, float Scale, int Team, int Style, float Radius, float Age) const
{
    if (!Ring || Age >= .17f) { return; }
    const float Progress = FMath::Clamp(Age / .17f, 0.f, 1.f);
    const float Size = Scale * Radius * (Style == 3 || Style == 4 ? 3.2f : 2.f) * FMath::Lerp(.65f, 2.45f, Progress);
    const auto Color = Team < 0 ? FColor(143,55,255) : Team == 0 ? FColor(22,126,255) : FColor(255,36,36);
    auto Tint = FMath::Lerp(FLinearColor(Color), FLinearColor::White, .74f);
    Tint.A = 1.f - Progress;
    Hud.DrawTexture(Ring, At.X - Size * .5, At.Y - Size * .5, Size, Size, 0, 0, 1, 1, Tint);
}

void FCourtEffects::DrawMuzzle(AHUD& Hud, int Seat, const FMatchView& View, const Skirmball::FSportMatch* Local,
                               const Skirmball::FChallengerSockets& Sockets, FVector2D Athlete, float Scale, float PoseTime, float Behind) const
{
    using namespace Skirmball;
    const auto* Player = Local ? &Local->Player(Seat) : nullptr;
    const auto& Gesture = View.From.Gestures[Seat];
    if (Player ? Player->bInLocker || Player->IsDown() || Player->Kit.Active() != Player->LastDischarge
               : (View.From.Pose[Seat] & 4) || (Gesture.Effects & 64) || !(Gesture.Effects & 8)) { return; }
    const float Age = Player ? Player->WeaponAge - Behind : View.Age(Gesture.LastShot);
    constexpr float Duration = .088f;
    if (Age >= Duration || Age < -FSportMatch::RuleSeconds) { return; }
    const auto Item = Player ? Player->Kit.Active() : static_cast<ECapacity>(View.From.Equipment[Seat]);
    const auto* Weapon = FWeaponDefinition::For(Item);
    if (!Weapon) { return; }
    FPoint Offset = Sockets.Outlet, Axis = Sockets.Direction;
    if (!Sockets.Matches(static_cast<int>(Item), PoseTime) || Axis.LengthSquared() <= .99f)
    {
        const auto Sight = Player ? Player->Sight : View.Player(Seat).Sight;
        Weapon->Barrel({}, Sight, FMath::Max(0.f, Age), Offset, Axis);
    }
    const FVector2D Tip = Athlete + FVector2D(Offset.X, -Offset.Y) * Scale;
    const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Axis.X, Axis.Y));
    const float Flash = 1.f - FMath::Max(0.f, Age) / Duration;
    const float Expansion = FMath::Min(1.f, (1.f - Flash) / .44f);
    FVector2D AuthoredSize;
    switch (Item)
    {
        case ECapacity::Sniper: AuthoredSize = {12, 49}; break;
        case ECapacity::Rifle: AuthoredSize = {24, 31}; break;
        case ECapacity::Grenade: AuthoredSize = {26, 19}; break;
        case ECapacity::Pistol: AuthoredSize = {30, 23}; break;
        default: return;
    }
    const FVector2D Front = AuthoredSize * FVector2D(.63f + .37f * Expansion, .44f + .56f * Expansion) * (.0369f / .75f);
    DrawFrame(Hud, TEXT("muzzle-light"), 0.f, Tip, Angle, FVector2D(Scale * 7.f), {1, 1, 1, Flash * .43f});
    DrawFrame(Hud, TEXT("muzzle-light"), 0.f, Tip, Angle, FVector2D(Scale * 1.6f), {1, 1, 1, Flash * .63f});
    DrawFrame(Hud, TEXT("pressure-front"), 0.f, Tip, Angle, Front * Scale, {1, 1, 1, FMath::Min(1.f, Flash / .68f)});
}

void FCourtEffects::DrawImpact(AHUD& Hud, const FCombatFieldView& Field, FVector2D At, float Scale, bool Blast, bool Critical, int Value, float Radius, float Age)
{
    const FVector2D Unit(Scale, Scale);
    if (Blast)
    {
        DrawFrame(Hud, TEXT("blast"), Age, At, 0, Unit * (Radius / 3.2f), FLinearColor::White, &Field);
        return;
    }
    const TCHAR *Kind = Value == 0 ? TEXT("blocked") : Critical ? TEXT("critical") : TEXT("normal");
    if (Age < .15f)
    {
        DrawFrame(Hud, Kind, Age, At, 0, Unit, FLinearColor::White);
    }
    Labels.Add({At, Value, Critical, Age});
}

void FCourtEffects::DrawDamageLabels(AHUD& Hud, float Scale) const
{
    const FVector2D Unit(Scale, Scale);
    for (const auto& Label : Labels)
    {
        const float Time = FMath::Clamp(Label.Age / .52f, 0.f, 1.f), Rise = Time * (2 - Time);
        const FVector2D Size = Unit * (1.18f - .53f * Rise);
        const FLinearColor Tint(1, 1, 1, FMath::Clamp(FMath::Min(Label.Age / .028f, (1 - Time) / .42f), 0.f, 1.f));
        const auto Position = Label.At + FVector2D(147. / 128 + .09, -.09 - 1.935 * Rise) * Scale;
        if (Label.bCritical)
        {
            DrawFrame(Hud, Label.Value < 10 ? TEXT("label-plate-small") : TEXT("label-plate-large"), 0, Position, 0, Size, Tint);
        }
        static constexpr int Advances[] = {443, 285, 438, 432, 493, 436, 437, 409, 433, 433};
        const int Type = Label.Value == 0 ? 2 : Label.bCritical ? 1 : 0;
        const double UnitWidth = .045 * 17. / 1000. * Size.X;
        int Digits[10], Count = 0;
        int Amount = FMath::Max(0, Label.Value);
        double TotalWidth = 0.;
        do
        {
            const int Digit = Amount % 10;
            Digits[Count++] = Digit;
            TotalWidth += Advances[Digit] * UnitWidth;
            Amount /= 10;
        } while (Amount);
        double Pen = Position.X - TotalWidth * .5;
        while (Count)
        {
            const int Digit = Digits[--Count];
            const double Width = Advances[Digit] * UnitWidth;
            DrawFrame(Hud, LabelGlyphs[Type][Digit], 0, FVector2D(Pen + .5 * Width, Position.Y), 0, Size, Tint);
            Pen += Width;
        }
    }
}

void FCourtEffects::DrawProjectiles(const FCombatFieldView& Field, const FMatchView& View, FVector2D Origin, float Scale) const
{
    const auto& Frame = View.From;
    for (int I = 0; I < Frame.ShotViews.Num(); ++I)
    {
        const auto& Shot = Frame.ShotViews[I];
        const auto Sample = View.Projectile(I);
        Projectiles.Draw(Field, Origin + FVector2D(Sample.Ground.X, -Sample.Ground.Y) * Scale, Scale, Shot.Team, Shot.Style,
                 90.f - Shot.Direction * (360.f / 256.f), Sample.Age, Shot.Radius * .01f, Shot.LifeMs * .001f, Sample.Opacity);
    }
}

void FCourtEffects::DrawContacts(AHUD& Hud, const FCombatFieldView& Field, const FMatchView& View, const Skirmball::FSportMatch* Local,
                                 FVector2D Origin, float Scale)
{
    Labels.Reset();
    if (Local)
    {
        using Skirmball::FCourtEffect;
        const auto& Match = *Local;
        for (int I = 0; I < Match.NumEffects(); ++I)
        {
            const auto &E = Match.Effect(I);
            const auto At = Screen(E.Position, Origin, Scale);
            // Impact clips start on the rule step that creates them, at the same time as damage.
            const float Age = FMath::Max(0.f, Match.ElapsedSeconds() - E.BornSeconds);
            if (E.Kind == FCourtEffect::SurfaceContact) { DrawSurfaceContact(Hud, At, Scale, E.Team, E.Value, E.Radius, Age); }
            else if (E.Kind != FCourtEffect::ArtilleryLanding)
            {
                DrawImpact(Hud, Field, At, Scale, E.Kind == FCourtEffect::Blast, E.Kind == FCourtEffect::CriticalImpact, E.Value, E.Radius, Age);
            }
        }
        return;
    }
    for (const auto& Cue : View.From.Cues)
    {
        if (Cue.Kind == FCourtCue::SurfaceContact)
        {
            DrawSurfaceContact(Hud, Origin + FVector2D(Cue.At.X, -Cue.At.Y) * (.01 * Scale), Scale, Cue.SurfaceTeam, Cue.Value,
                               Cue.Radius * .01f, View.Age(Cue.Born));
        }
        else if (Cue.Kind == FCourtCue::Impact || Cue.Kind == FCourtCue::CriticalImpact || Cue.Kind == FCourtCue::Blast)
        {
            DrawImpact(Hud, Field, Origin + FVector2D(Cue.At.X, -Cue.At.Y) * (.01 * Scale), Scale,
                       Cue.Kind == FCourtCue::Blast, Cue.Kind == FCourtCue::CriticalImpact, Cue.Value, Cue.Radius * .01f, FMath::Max(0.f, View.Age(Cue.Born)));
        }
    }
}

void FCourtEffects::DrawGround(AHUD& Hud, const FCombatFieldView& Field, const FMatchView& View, FVector2D Origin, float Scale) const
{
    for (int I = 0; I < View.From.ShotViews.Num(); ++I)
    {
        const auto& Shot = View.From.ShotViews[I];
        if (Shot.Style != 1 || Shot.Fade < 255) { continue; }
        const FVector2D Ground = View.ShotPosition(I);
        DrawFlightShadow(Hud, Origin + FVector2D(Ground.X, -Ground.Y) * Scale, Scale);
        DrawWarning(Field, Origin + FVector2D(Shot.Landing.X, -Shot.Landing.Y) * (.01 * Scale), Scale, 3.8f, View.Age(Shot.Born));
    }
    for (const auto& Cue : View.From.Cues)
    {
        const FVector2D At = Origin + FVector2D(Cue.At.X, -Cue.At.Y) * (.01 * Scale);
        if (Cue.Kind == FCourtCue::Wreck)
        {
            const Skirmball::FWreckStyle Style(Cue.WreckId, static_cast<Skirmball::EFleetRole>(Cue.WreckModel()), Cue.WreckBearing());
            DrawWreck(Hud, Style, At, Scale, Cue.HasWreckAnimation() ? View.Age(Cue.Born) : 2.f,
                      Cue.Cleaning * (Skirmball::FWreckMark::WipeSeconds / 255.f));
        }
        else if (Cue.Kind == FCourtCue::Warning || Cue.Kind == FCourtCue::ArtilleryWarning)
        {
            DrawWarning(Field, At, Scale, Cue.Radius * .01f, View.Age(Cue.Born));
        }
    }
}
