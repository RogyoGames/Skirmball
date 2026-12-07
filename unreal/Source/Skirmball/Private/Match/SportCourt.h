#pragma once
#include "ArenaGeometry.h"

namespace Skirmball
{
class FSportCourt
{
public:
    static FPoint Clip(FPoint Point, float Radius);
    static FPoint Constrain(FPoint Point, float Radius);
    static int WallCount();
    static float WallRadius(int Wall);
    static float WallLength(int Wall);
    static float NearestWall(int Wall, FPoint Position, FPoint& Nearest, float& Station);
    static FPoint WallAt(int Wall, float Station, FPoint& Tangent);
    static FPoint Gate(int Index);
    static FPoint Inward(int Index);
    static FPoint Hatch(int Index);
};
}
