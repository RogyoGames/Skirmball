#pragma once

#include "CoreMinimal.h"

class UCanvas;
class UTexture2D;

namespace Skirmball
{
struct FScannerBeam
{
    FVector2D Lens;
    FVector2D Left;
    FVector2D Right;
    float Opacity;
};

// Blend the authored scan texture over the court in scene light. Coordinates are canvas pixels.
SKIRMBALLRENDERING_API bool DrawScannerBeam(UCanvas& Canvas, UTexture2D& Art, const FScannerBeam& Beam);
}
