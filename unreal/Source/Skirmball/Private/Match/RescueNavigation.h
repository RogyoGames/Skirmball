#pragma once
#include "ArenaGeometry.h"
#include <vector>

namespace Skirmball
{
// Static court clearance is shared. Each referee owns its pathfinding scratch storage.
class FRescueNavigation
{
public:
    FRescueNavigation();
    static bool Clear(FPoint At);
    float Route(FPoint From, FPoint To, std::vector<FPoint>& Path);
private:
    static bool Line(FPoint From, FPoint To);
    int ClosestCell(FPoint At) const;
    std::vector<int> Parent, Queue;
    std::vector<FPoint> Reverse;
};
}
