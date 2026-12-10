#pragma once

#include "CoreMinimal.h"

class UCanvas;

namespace Skirmball
{
void DrawRosterPlate(UCanvas& Canvas, float X, float Y, float Width, float Height, float Radius, FLinearColor Color, float Stroke = 0.f);
}
