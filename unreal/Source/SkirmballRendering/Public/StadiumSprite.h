#pragma once

#include "CoreMinimal.h"

class UCanvas;
class UTexture2D;

namespace Skirmball
{
struct FStadiumSpriteLighting
{
    FLinearColor WorldRect;
    FLinearColor CueData = FLinearColor::Transparent;
    FLinearColor TeamColor = FLinearColor::Transparent;
    float Mode = 1.f;
    float CentreRadius = 0.f;
};

struct FStadiumSurfaceMaps
{
    UTexture2D* Circuits;
    UTexture2D* Fixtures;
};

SKIRMBALLRENDERING_API bool DrawStadiumSprite(UCanvas& Canvas, UTexture2D& Art, UTexture2D& Cues,
    UTexture2D& Field, UTexture2D* Boundary, FVector2D Corner, FVector2D Size,
    const FStadiumSpriteLighting& Lighting, bool FlipY, float Yaw = 0.f, float UVInset = 0.f,
    const FStadiumSurfaceMaps* Surface = nullptr);
}
