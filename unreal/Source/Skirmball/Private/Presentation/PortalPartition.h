#pragma once

#include "../Match/ArenaGeometry.h"
#include <array>

namespace Skirmball
{
// Coordinates are measured in viewport heights, with positive Y towards the top.
struct FBroadcastCell
{
    std::array<FPoint, 8> Corners {};
    int Count = 0;
    FPoint Centroid {};
    float Area = 0;

    float Fit(FPoint HalfExtent, float Minimum, float Maximum) const;
};

class FPortalPartition
{
public:
    void Update(bool Field, bool Home, bool Away, float Aspect, FPoint HomeDoor, float Seconds);
    const FBroadcastCell& Field() const { return Cells[0]; }
    const FBroadcastCell& Room(int Team) const { return Cells[Team + 1]; }
private:
    std::array<FBroadcastCell, 3> Cells {};
    std::array<float, 2> Shares {}, Velocities {};
};
}
