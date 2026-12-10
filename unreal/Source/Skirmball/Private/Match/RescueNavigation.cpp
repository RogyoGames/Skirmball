#include "RescueNavigation.h"
#include "SportCourt.h"
#include <limits>
#include <cstdint>

namespace Skirmball
{
namespace
{
struct FCourtClearance
{
    int HalfWidth = static_cast<int>(std::ceil(FSportCourt::End()));
    int HalfHeight = static_cast<int>(std::ceil(FSportCourt::Height() * .5f));
    int Width = 2 * HalfWidth + 1;
    std::vector<uint8_t> Open;
    FCourtClearance() : Open(Width * (2 * HalfHeight + 1))
    {
        for (int I = 0; I < static_cast<int>(Open.size()); ++I) { Open[I] = FRescueNavigation::Clear(Point(I)); }
    }
    FPoint Point(int I) const { return {float(I % Width - HalfWidth), float(I / Width - HalfHeight)}; }
};

const FCourtClearance& Grid()
{
    static const FCourtClearance Map;
    return Map;
}
}

FRescueNavigation::FRescueNavigation() : Parent(Grid().Open.size()), Queue(Parent.size()) {}

bool FRescueNavigation::Clear(FPoint At)
{
    return (FSportCourt::Constrain(At, .49f) - At).LengthSquared() < .00001f;
}

bool FRescueNavigation::Line(FPoint From, FPoint To)
{
    const int Steps = static_cast<int>(std::ceil(std::sqrt((To - From).LengthSquared()) * 3.f));
    for (int I = 1; I <= Steps; ++I)
    {
        if (!Clear(From.InterpolateTo(To, float(I) / Steps))) { return false; }
    }
    return true;
}

int FRescueNavigation::ClosestCell(FPoint At) const
{
    const auto& Map = Grid();
    const int X = static_cast<int>(std::nearbyint(At.X)) + Map.HalfWidth;
    const int Y = static_cast<int>(std::nearbyint(At.Y)) + Map.HalfHeight;
    int Result = -1;
    float Best = std::numeric_limits<float>::max();
    for (int J = std::max(0, Y - 2); J <= std::min(2 * Map.HalfHeight, Y + 2); ++J)
    {
        for (int K = std::max(0, X - 2); K <= std::min(Map.Width - 1, X + 2); ++K)
        {
            const int I = J * Map.Width + K;
            const auto Point = Map.Point(I);
            const float Distance = (At - Point).LengthSquared();
            if (Map.Open[I] && Distance < Best && Line(At, Point)) { Best = Distance; Result = I; }
        }
    }
    return Result;
}

float FRescueNavigation::Route(FPoint From, FPoint To, std::vector<FPoint>& Path)
{
    Path.clear();
    if (Line(From, To)) { Path.push_back(To); return std::sqrt((To - From).LengthSquared()); }
    const auto& Map = Grid();
    const int Start = ClosestCell(From), End = ClosestCell(To);
    if (Start < 0 || End < 0) { return std::numeric_limits<float>::infinity(); }
    std::fill(Parent.begin(), Parent.end(), -1);
    Queue[0] = Parent[Start] = Start;
    int Head = 0, Tail = 1;
    while (Head < Tail && Parent[End] < 0)
    {
        const int I = Queue[Head++];
        const auto Visit = [&](int Cell) {
            if (Cell >= 0 && Cell < static_cast<int>(Parent.size()) && Map.Open[Cell] && Parent[Cell] < 0)
            {
                Parent[Cell] = I;
                Queue[Tail++] = Cell;
            }
        };
        Visit(I - Map.Width);
        Visit(I + Map.Width);
        if (I % Map.Width > 0) { Visit(I - 1); }
        if (I % Map.Width + 1 < Map.Width) { Visit(I + 1); }
    }
    if (Parent[End] < 0) { return std::numeric_limits<float>::infinity(); }
    Reverse.clear();
    Reverse.push_back(To);
    for (int I = End; I != Start; I = Parent[I]) { Reverse.push_back(Map.Point(I)); }
    Reverse.push_back(Map.Point(Start));
    float Length = 0.f;
    for (int I = static_cast<int>(Reverse.size()) - 1; I >= 0; --I)
    {
        while (I > 0 && Line(From, Reverse[I - 1])) { --I; }
        Length += std::sqrt((From - Reverse[I]).LengthSquared());
        From = Reverse[I];
        Path.push_back(From);
    }
    return Length;
}
}
