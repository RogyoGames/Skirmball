#pragma once

#include "BatchedElements.h"

class UCanvas;
class UTexture2D;

namespace Skirmball
{
SKIRMBALLRENDERING_API TRefCountPtr<FBatchedElementParameters> MakeCombatFieldBatch(
    UCanvas& Canvas, UTexture2D& Boundary, FLinearColor ScreenToMask);
SKIRMBALLRENDERING_API void DrawCombatQuad(UCanvas& Canvas, FBatchedElementParameters& Parameters,
    const FTexture& Art, const FVector2D (&Positions)[4], const FVector2D (&Texels)[4], FLinearColor Tint);
}
