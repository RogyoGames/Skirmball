#include "ProjectileDrawing.h"
#include "Misc/Paths.h"
#include "CombatFieldDrawing.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "UObject/GCObject.h"

namespace Skirmball::ProjectilePalette
{
struct FShotCell { float U, V, UW, VH, Width, Height, OffsetX, OffsetY, End; };
struct FShotClip { int First, Count; };
#include "ShotPalettes.inl"
}

void FProjectileDrawing::Load(FCombatFieldDrawing& Field)
{
    Sheet = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("StadiumMedia/ShotPalettes.png"));
    Field.Register(Sheet);
}

void FProjectileDrawing::Collect(FReferenceCollector& Collector)
{
    Collector.AddReferencedObject(Sheet);
}

void FProjectileDrawing::Draw(const FCombatFieldView& Field, FVector2D At, float Scale, int Team, int Style, float Angle,
                              float Age, float Radius, float Life, float Opacity) const
{
    if (!Sheet || Team > 1 || Style < 0 || Style > 8) { return; }
    const bool Orb = Team < 0 || Style == 3 || Style == 4;
    const auto& Clip = Skirmball::ProjectilePalette::Clips[Team < 0 ? (Style == 3 ? 18 : 19) : Team * 9 + Style];
    int Index = Clip.First;
    while (Index + 1 < Clip.First + Clip.Count && Age >= Skirmball::ProjectilePalette::Cells[Index].End) { ++Index; }
    const auto& Frame = Skirmball::ProjectilePalette::Cells[Index];
    float Magnification = Orb ? Radius * (128.f / 29.44f) : 1.f;
    if (Orb) { Angle = 0.f; }
    if (Style == 1 && Life > 0.f)
    {
        const float Travel = FMath::Clamp(Age / Life, 0.f, 1.f);
        At.Y -= Scale * 1.08f * FMath::Sin(PI * Travel);
        Angle -= FMath::RadiansToDegrees(4.8f * Travel);
    }
    if (Style == 0) { Magnification *= 1.125f; }
    if (Style == 2 || Style == 6) { Magnification *= 1.5f; }
    const float Density = Magnification * Scale;
    const FVector2D Size(Frame.Width * Density, Frame.Height * Density);
    const auto Offset = (FVector2D(Frame.OffsetX, Frame.OffsetY) * Density).GetRotated(Angle);
    Field.Sprite(Sheet, At + Offset - Size * .5, Size, {Frame.U,Frame.V}, {Frame.UW,Frame.VH}, Angle, {1,1,1,Opacity});
}
