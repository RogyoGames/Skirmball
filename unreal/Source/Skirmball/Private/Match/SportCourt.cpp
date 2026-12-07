#include "SportCourt.h"
#include <iterator>
#include <limits>

namespace Skirmball
{
namespace
{
struct FBarrier { FPoint Points[15]; float Stations[15]; float Radius; FPoint Min, Max; };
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
    for (int I = 0; I < WallCount(); ++I)
    {
        const auto& B = Barriers[I];
        if (Point.X < B.Min.X-Radius || Point.X > B.Max.X+Radius || Point.Y < B.Min.Y-Radius || Point.Y > B.Max.Y+Radius) { continue; }
        FPoint Nearest; float Station;
        const float Distance = NearestWall(I,Point,Nearest,Station);
        if (Distance >= B.Radius+Radius) { continue; }
        const FPoint Normal = Distance*Distance > .00001f ? (Point-Nearest)*(1.f/Distance) : FPoint{1,0};
        Point = Nearest + Normal*(B.Radius+Radius);
    }
    for (FPoint Station : Stations) { Point = PushBox(Point, Station, {1.1f, 1.1f}, Radius); }
    for (float Side : {-1.f, 1.f}) { Point = PushBox(Point, {Side * 33.08f, 0}, {1.08f, 3.5f}, Radius); }
    return Clip(Point, Radius);
}

int FSportCourt::WallCount() { return static_cast<int>(std::size(Barriers)); }
float FSportCourt::WallRadius(int Wall) { return Barriers[Wall].Radius; }
float FSportCourt::WallLength(int Wall) { return Barriers[Wall].Stations[14]; }

float FSportCourt::NearestWall(int Wall, FPoint Position, FPoint& Nearest, float& Station)
{
    const auto& B = Barriers[Wall];
    float Best = std::numeric_limits<float>::max();
    for (int I=1; I<15; ++I)
    {
        const FPoint Segment = B.Points[I]-B.Points[I-1];
        const float T = std::clamp((Position-B.Points[I-1]).Dot(Segment)/std::max(.000001f,Segment.LengthSquared()),0.f,1.f);
        const FPoint Sample = B.Points[I-1]+Segment*T;
        const float Squared = (Position-Sample).LengthSquared();
        if (Squared >= Best) { continue; }
        Best = Squared; Nearest = Sample;
        Station = B.Stations[I-1]+std::sqrt((Sample-B.Points[I-1]).LengthSquared());
    }
    return std::sqrt(Best);
}

FPoint FSportCourt::WallAt(int Wall, float Station, FPoint& Tangent)
{
    const auto& B = Barriers[Wall];
    int I = 1;
    while (I<14 && Station>B.Stations[I]) { ++I; }
    const FPoint Segment = B.Points[I]-B.Points[I-1];
    Tangent = Segment*(1.f/std::sqrt(Segment.LengthSquared()));
    return B.Points[I-1]+Tangent*(std::clamp(Station,B.Stations[I-1],B.Stations[I])-B.Stations[I-1]);
}

FPoint FSportCourt::Gate(int Index) { return Gates[std::clamp(Index, 0, 5)]; }
FPoint FSportCourt::Inward(int Index) { return GateDirections[std::clamp(Index, 0, 5)]; }
FPoint FSportCourt::Hatch(int Index) { return Hatches[std::clamp(Index, 0, 3)]; }
}
