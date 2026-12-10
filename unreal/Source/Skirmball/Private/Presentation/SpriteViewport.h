#pragma once

#include "CoreMinimal.h"

class UCanvas;

// The origin is the unrotated top-left corner in the shared viewport. The pivot uses normalized sprite coordinates.
namespace Skirmball
{
bool SpriteIntersectsViewport(FVector2D ViewSize, FVector2D Corner, FVector2D Size, FVector2D Pivot, float Yaw);
bool ShouldDrawSprite(const UCanvas& Canvas, FVector2D Corner, FVector2D Size, FVector2D Pivot, float Yaw);
}
