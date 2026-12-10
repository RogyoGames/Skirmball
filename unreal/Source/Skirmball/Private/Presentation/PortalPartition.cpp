#include "PortalPartition.h"
#include <limits>

namespace Skirmball
{
namespace
{
void Clip(FBroadcastCell& Cell, FPoint Normal, float Distance)
{
    if (!Cell.Count) { return; }
    const auto Before = Cell.Corners;
    const int Count = Cell.Count;
    Cell.Count = 0;
    FPoint Previous = Before[Count - 1];
    float Last = Previous.Dot(Normal) - Distance;
    for (int I = 0; I < Count; ++I)
    {
        const FPoint Next = Before[I];
        const float Current = Next.Dot(Normal) - Distance;
        if ((Last < 0.f && Current > 0.f) || (Last > 0.f && Current < 0.f))
        {
            Cell.Corners[Cell.Count++] = Previous.InterpolateTo(Next, Last / (Last - Current));
        }
        if (Current <= 0.f) { Cell.Corners[Cell.Count++] = Next; }
        Last = Current;
        Previous = Next;
    }
}

void Measure(FBroadcastCell& Cell)
{
    double TwiceArea = 0., X = 0., Y = 0.;
    for (int I = 0; I < Cell.Count; ++I)
    {
        const FPoint A = Cell.Corners[I], B = Cell.Corners[(I + 1) % Cell.Count];
        const double Cross = double(A.X) * B.Y - double(A.Y) * B.X;
        TwiceArea += Cross;
        X += Cross * (A.X + B.X);
        Y += Cross * (A.Y + B.Y);
    }
    if (TwiceArea <= 0.) { Cell = {}; return; }
    Cell.Area = float(TwiceArea * .5);
    Cell.Centroid = {float(X / (3. * TwiceArea)), float(Y / (3. * TwiceArea))};
}

// The pitch and its two opposing doorway sites lie on one line. Both power-cell
// seams have the same normal. The area on one side of a seam is the distribution
// of the sum of two uniform coordinates on the viewport rectangle.
float CutForArea(float Fraction, float SpanX, float SpanY)
{
    const float Long = std::max(SpanX, SpanY), Short = std::min(SpanX, SpanY);
    const float Tail = std::min(Fraction, 1.f - Fraction);
    if (Tail >= Short / (2.f * Long)) { return (Fraction - .5f) * Long; }
    const float Cut = (Long + Short) * .5f - std::sqrt(2.f * Long * Short * Tail);
    return Fraction < .5f ? -Cut : Cut;
}
}

void FPortalPartition::Update(bool ShowField, bool Home, bool Away, float Aspect, FPoint HomeDoor, float Seconds)
{
    const int Rooms = int(Home) + int(Away);
    const float Share = ShowField ? (Rooms == 2 ? .18f : .27f) : 1.f / std::max(1, Rooms);
    const float Decay = std::exp(-15.f * Seconds);
    for (int Team = 0; Team < 2; ++Team)
    {
        const float Target = (Team == 0 ? Home : Away) ? Share : 0.f;
        const float Distance = Shares[Team] - Target;
        const float Step = (Velocities[Team] + 15.f * Distance) * Seconds;
        Velocities[Team] = (Velocities[Team] - 15.f * Step) * Decay;
        const float Residual = (Distance + Step) * Decay;
        if (std::abs(Residual) < .00004f && std::abs(Velocities[Team]) < .0005f)
        {
            Shares[Team] = Target;
            Velocities[Team] = 0.f;
        }
        else { Shares[Team] = std::clamp(Target + Residual, 0.f, 1.f); }
    }

    float Active[3] = {std::max(0.f, 1.f - Shares[0] - Shares[1]), Shares[0], Shares[1]};
    for (float& Value : Active) { if (Value <= .0001f) { Value = 0.f; } }
    const float Total = Active[0] + Active[1] + Active[2];
    const FPoint Normal {std::copysign(.43f * Aspect, HomeDoor.X), std::copysign(.28f, HomeDoor.Y)};
    const float Mid = Normal.Dot({Aspect * .5f, .5f});
    const float SpanX = std::abs(Normal.X * Aspect), SpanY = std::abs(Normal.Y);
    const float AwayCut = Mid + CutForArea(Active[2] / Total, SpanX, SpanY);
    const float HomeCut = Mid + CutForArea(1.f - Active[1] / Total, SpanX, SpanY);
    for (int I = 0; I < 3; ++I)
    {
        auto& Cell = Cells[I];
        Cell = {};
        if (Active[I] == 0.f) { continue; }
        Cell.Count = 4;
        Cell.Corners = {{{0, 0}, {Aspect, 0}, {Aspect, 1}, {0, 1}}};
        if (I != 1 && Active[1] > 0.f) { Clip(Cell, Normal, HomeCut); }
        if (I != 2 && Active[2] > 0.f) { Clip(Cell, Normal * -1.f, -AwayCut); }
        if (I == 1) { Clip(Cell, Normal * -1.f, -HomeCut); }
        if (I == 2) { Clip(Cell, Normal, AwayCut); }
        Measure(Cell);
    }
}

float FBroadcastCell::Fit(FPoint Extent, float Minimum, float Maximum) const
{
    float Zoom = Minimum;
    for (int I = 0; I < Count; ++I)
    {
        const FPoint A = Corners[I], Edge = Corners[(I + 1) % Count] - A, Delta = Centroid - A;
        const float Clearance = 2.f * std::abs(Edge.X * Delta.Y - Edge.Y * Delta.X);
        if (Clearance > .00001f)
        {
            Zoom = std::max(Zoom, (std::abs(Edge.Y) * Extent.X + std::abs(Edge.X) * Extent.Y) / Clearance);
        }
    }
    return std::min(Zoom, Maximum);
}
}
