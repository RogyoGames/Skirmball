#include "SportCourt.h"
#include <iterator>

namespace Skirmball
{
namespace
{
struct FBarrier { FPoint Start; FPoint End; float Radius; };
#include "CourtData.inl"

FPoint PushBox(FPoint Point, FPoint Center, FPoint HalfSize, float Radius)
{
    const FPoint Local = Point - Center;
    const FPoint Penetration {HalfSize.X + Radius - std::abs(Local.X), HalfSize.Y + Radius - std::abs(Local.Y)};
    if (Penetration.X <= 0.f || Penetration.Y <= 0.f) { return Point; }
    if (Penetration.X < Penetration.Y) { Point.X += std::copysign(Penetration.X, Local.X); }
    else { Point.Y += std::copysign(Penetration.Y, Local.Y); }
    return Point;
}
}

FPoint FSportCourt::Clip(FPoint Point, float Radius)
{
    Point.X = std::clamp(Point.X, -CourtEnd + Radius, CourtEnd - Radius);
    const int Index = std::clamp(static_cast<int>((Point.X + CourtEnd) * 16), 0, static_cast<int>(std::size(EdgeHeights)) - 2);
    const float Edge = std::max(0.f, std::min(EdgeHeights[Index], EdgeHeights[Index + 1]) - Radius);
    Point.Y = std::clamp(Point.Y, -Edge, Edge);
    return Point;
}

FPoint FSportCourt::Constrain(FPoint Point, float Radius)
{
    Point = Clip(Point, Radius);
    for (const FBarrier& Barrier : Barriers)
    {
        const FPoint Segment = Barrier.End - Barrier.Start;
        const float Fraction = std::clamp((Point - Barrier.Start).Dot(Segment) / std::max(.000001f, Segment.LengthSquared()), 0.f, 1.f);
        const FPoint Nearest = Barrier.Start + Segment * Fraction;
        const FPoint Delta = Point - Nearest;
        const float Minimum = Radius + Barrier.Radius;
        if (Delta.LengthSquared() < Minimum * Minimum)
        {
            const FPoint Unit = Delta.LengthSquared() < .000001f ? FPoint{1, 0} : Delta * (1.f / std::sqrt(Delta.LengthSquared()));
            Point = Nearest + Unit * Minimum;
        }
    }
    for (FPoint Station : Stations) { Point = PushBox(Point, Station, {1.1f, 1.1f}, Radius); }
    for (float Side : {-1.f, 1.f}) { Point = PushBox(Point, {Side * 33.08f, 0}, {1.08f, 3.5f}, Radius); }
    return Clip(Point, Radius);
}

FPoint FSportCourt::Gate(int Index) { return Gates[std::clamp(Index, 0, 5)]; }
FPoint FSportCourt::Inward(int Index) { return GateDirections[std::clamp(Index, 0, 5)]; }
FPoint FSportCourt::Hatch(int Index) { return Hatches[std::clamp(Index, 0, 3)]; }
}
