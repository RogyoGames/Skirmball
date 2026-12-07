#pragma once
#include "ArenaGeometry.h"

namespace Skirmball
{
class FSportCourt
{
public:
    static FPoint Clip(FPoint Point, float Radius);
    static FPoint Constrain(FPoint Point, float Radius);
    static FPoint Gate(int Index);
    static FPoint Inward(int Index);
    static FPoint Hatch(int Index);
};
}
