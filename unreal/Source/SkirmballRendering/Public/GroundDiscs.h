#pragma once

#include "CoreMinimal.h"

class UCanvas;
class UTexture2D;

namespace Skirmball
{
inline constexpr int32 MaxGroundDiscs = 8;

struct FGroundDisc
{
    FVector2D Center;
    float Diameter;
    FLinearColor Tint;
};

// Composite the ordered ground markers over the actual court, including lights beneath the players.
SKIRMBALLRENDERING_API bool DrawGroundDiscs(UCanvas& Canvas, UTexture2D& Mask, TConstArrayView<FGroundDisc> Discs);
}
