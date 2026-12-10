#include "SpriteViewport.h"
#include "Engine/Canvas.h"
#include "Misc/CommandLine.h"

bool Skirmball::SpriteIntersectsViewport(FVector2D ViewSize, FVector2D Corner, FVector2D Size, FVector2D Pivot, float Yaw)
{
    // Keep an extra physical pixel at the edges for filtered samples and floating-point rounding.
    constexpr double Margin = 1.;
    if (Yaw == 0.f)
    {
        const FVector2D End = Corner + Size;
        return FMath::Max(Corner.X, End.X) >= -Margin && FMath::Min(Corner.X, End.X) <= ViewSize.X + Margin &&
               FMath::Max(Corner.Y, End.Y) >= -Margin && FMath::Min(Corner.Y, End.Y) <= ViewSize.Y + Margin;
    }

    // All four rotated corners stay inside this circle. It also encloses sprites with an off-centre gate hinge.
    const FVector2D Anchor = Corner + Size * Pivot;
    const FVector2D Arm(FMath::Max(FMath::Abs(Pivot.X), FMath::Abs(1. - Pivot.X)) * Size.X,
                        FMath::Max(FMath::Abs(Pivot.Y), FMath::Abs(1. - Pivot.Y)) * Size.Y);
    const double Dx = FMath::Max3(-Margin - Anchor.X, Anchor.X - ViewSize.X - Margin, 0.);
    const double Dy = FMath::Max3(-Margin - Anchor.Y, Anchor.Y - ViewSize.Y - Margin, 0.);
    return Dx * Dx + Dy * Dy <= Arm.SizeSquared();
}

bool Skirmball::ShouldDrawSprite(const UCanvas& Canvas, FVector2D Corner, FVector2D Size, FVector2D Pivot, float Yaw)
{
#if !UE_BUILD_SHIPPING
    static const bool DrawOffscreen = FParse::Param(FCommandLine::Get(), TEXT("SkirmballDrawOffscreen"));
    if (DrawOffscreen) { return true; }
#endif
    return SpriteIntersectsViewport(FVector2D(Canvas.SizeX, Canvas.SizeY), Corner, Size, Pivot, Yaw);
}
