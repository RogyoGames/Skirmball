#include "SportCourt.h"
#include <array>
#include <iterator>
#include <limits>

namespace Skirmball
{
namespace
{
struct FBarrier { FPoint Points[15]; float Stations[15]; float Radius; FPoint Min, Max; };
#include "CourtData.inl"

template <size_t Count>
float FirstCrossing(FPoint From, FPoint To, const FPoint (&Points)[Count], bool Closed, float First,
                    bool EnteringOnly = false)
{
    const FPoint Travel = To - From;
    const auto Cross = [](FPoint A, FPoint B) { return A.X * B.Y - A.Y * B.X; };
    size_t Previous = Closed ? Count-1 : 0;
    for (size_t I = Closed ? 0 : 1; I < Count; ++I)
    {
        const auto Edge = Points[I] - Points[Previous];
        const auto Offset = Points[Previous] - From;
        Previous = I;
        const float Divisor = Cross(Travel, Edge);
        if (std::abs(Divisor) < .000001f || (EnteringOnly && Divisor > 0.f))
        {
            continue;
        }
        const float Along = Cross(Offset, Edge) / Divisor, Across = Cross(Offset, Travel) / Divisor;
        if (Along >= 0.f && Along <= 1.f && Along < First && Across >= 0.f && Across <= 1.f) { First = Along; }
    }
    return First;
}

bool InsideRail(FPoint Point)
{
    bool Inside = false;
    for (size_t I = 0, J = std::size(InnerRail)-1; I < std::size(InnerRail); J = I++)
    {
        const auto A = InnerRail[J], B = InnerRail[I];
        if ((A.Y > Point.Y) != (B.Y > Point.Y) && Point.X < A.X + (B.X - A.X) * (Point.Y - A.Y) / (B.Y - A.Y))
        {
            Inside = !Inside;
        }
    }
    return Inside;
}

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
    for (float Side : {-1.f, 1.f}) { Point = PushBox(Point, {Side * (GoalLineX + 1.08f), 0}, {1.08f, NetHalfWidth}, Radius); }
    return Clip(Point, Radius);
}

namespace
{
float SegmentDistanceSquared(FPoint Point, FPoint Start, FPoint End)
{
    const FPoint Segment = End - Start;
    const float Fraction = std::clamp((Point - Start).Dot(Segment) / std::max(.000001f, Segment.LengthSquared()), 0.f, 1.f);
    return (Point - (Start + Segment * Fraction)).LengthSquared();
}

bool BlocksTravel(const FBarrier& Wall, FPoint From, FPoint To, float Clearance)
{
    if (std::min(From.X, To.X) > Wall.Max.X + Clearance || std::max(From.X, To.X) < Wall.Min.X - Clearance ||
        std::min(From.Y, To.Y) > Wall.Max.Y + Clearance || std::max(From.Y, To.Y) < Wall.Min.Y - Clearance) { return false; }
    const FPoint Travel = To - From;
    const float Radius = Wall.Radius + Clearance;
    const auto Cross = [](FPoint A, FPoint B) { return A.X * B.Y - A.Y * B.X; };
    for (size_t I = 1; I < std::size(Wall.Points); ++I)
    {
        const FPoint A = Wall.Points[I - 1], B = Wall.Points[I], Edge = B - A;
        const float Divisor = Cross(Travel, Edge);
        if (std::abs(Divisor) > .00001f)
        {
            const float Along = Cross(A - From, Edge) / Divisor, Across = Cross(A - From, Travel) / Divisor;
            if (Along >= 0.f && Along <= 1.f && Across >= 0.f && Across <= 1.f) { return true; }
        }
        if (SegmentDistanceSquared(A, From, To) <= Radius * Radius || SegmentDistanceSquared(B, From, To) <= Radius * Radius ||
            SegmentDistanceSquared(To, A, B) <= Radius * Radius || SegmentDistanceSquared(From, A, B) <= Radius * Radius) { return true; }
    }
    return false;
}
}

bool FSportCourt::Blocked(FPoint From, FPoint To, float Clearance)
{
    for (const FBarrier& Wall : Barriers)
    {
        if (BlocksTravel(Wall, From, To, Clearance)) { return true; }
    }
    return false;
}

float FSportCourt::FirstCoverContact(FPoint From, FPoint To, float Radius, FPoint& Outward)
{
    float First = std::numeric_limits<float>::infinity();
    Outward = {};
    for (int I = 0; I < WallCount(); ++I)
    {
        if (!BlocksTravel(Barriers[I], From, To, Radius)) { continue; }
        float Low = 0.f, High = 1.f;
        for (int Step = 0; Step < 12; ++Step)
        {
            const float Mid = (Low + High) * .5f;
            if (BlocksTravel(Barriers[I], From, From.InterpolateTo(To, Mid), Radius)) { High = Mid; }
            else { Low = Mid; }
        }
        const FPoint Hit = From.InterpolateTo(To, Low);
        FPoint Spine;
        float Station;
        NearestWall(I, Hit, Spine, Station);
        const FPoint Normal = UnitDirection(Hit - Spine, UnitDirection(To - From, {1, 0}) * -1.f);
        if (High < First && (To - From).Dot(Normal) < 0.f)
        {
            First = High;
            Outward = Normal;
        }
    }
    return First;
}

FPoint FSportCourt::SteerAroundCover(FPoint From, FPoint To)
{
    const auto Gap = To - From;
    if (Gap.LengthSquared() < .24f)
    {
        return {};
    }
    const auto Dir = UnitDirection(Gap);
    if (!FSportCourt::Blocked(From, From + Dir * 2.f, .49f))
    {
        return Dir;
    }
    FPoint Side{Dir.Y, -Dir.X};
    if (FSportCourt::Blocked(From, From + (Dir * .4f + Side) * 2.f, .49f))
    {
        Side = Side * -1.f;
    }
    return UnitDirection(Dir * .23f + Side, Side);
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

float FSportCourt::End() { return CourtEnd; }
FPoint FSportCourt::TunnelEnd(int Index)
{
    return Gate(Index) - Inward(Index) * TunnelDepths[std::clamp(Index, 0, 5)];
}

FPoint FSportCourt::NearestHomeStation(FPoint Position, int Team)
{
    FPoint Nearest;
    float Best = std::numeric_limits<float>::max();
    for (auto Station : Stations)
    {
        const float Distance = (Position - Station).LengthSquared();
        if ((Station.X < 0.f) == (Team == 0) && Distance < Best) { Best = Distance; Nearest = Station; }
    }
    return Nearest;
}

FPoint FSportCourt::RecoveryPoint(FPoint Position, int Team)
{
    auto Nearest = NearestHomeStation(Position, Team);
    Nearest.Y -= Nearest.Y == 0.f ? 0.f : std::copysign(2.1f, Nearest.Y);
    return Nearest;
}

FPoint FSportCourt::ConstrainRunner(FPoint Previous, FPoint Target, int Team, bool Carrying)
{
    const FPoint Door = Gate(4 + Team), Offset = Target - Door;
    if (!Carrying && Offset.LengthSquared() < 12.f)
    {
        const FPoint Forward = Inward(4 + Team), Across = {Forward.Y, -Forward.X};
        const float Lateral = Offset.Dot(Across);
        if (Offset.Dot(Forward) < 2.35f && std::abs(Lateral) < 1.84f) { return Target; }
        const FPoint Before = Previous - Door;
        if (Before.Dot(Forward) < .85f && std::abs(Before.Dot(Across)) <= 1.85f)
        {
            return Door + Across * std::clamp(Lateral, -1.84f, 1.84f) + Forward * Offset.Dot(Forward);
        }
    }
    return Constrain(Target, .49f);
}

FPoint FSportCourt::Gate(int Index) { return Gates[std::clamp(Index, 0, 5)]; }
FPoint FSportCourt::Inward(int Index) { return GateDirections[std::clamp(Index, 0, 5)]; }
bool FSportCourt::NearHomeStation(FPoint Position, int Team)
{
    for (const FPoint Station : Stations)
    {
        if ((Station.X < 0) != (Team == 0)) { continue; }
        const FPoint Offset = Position - Station;
        if (std::max(std::abs(Offset.X), std::abs(Offset.Y)) <= 1.36f) { return true; }
    }
    return false;
}
float FSportCourt::BallCampExit(FPoint From, FPoint To, float StartHeight, float EndHeight, float Radius)
{
    const float Entry = FirstCampEntry(From, To);
    if (Entry > 1.f) { return Entry; }
    const float Mouth = NetHalfWidth - Radius;
    const auto Contact = From.InterpolateTo(To, Entry);
    const float Height = StartHeight + (EndHeight - StartHeight) * Entry;
    if (std::abs(Contact.Y) >= Mouth || Height >= 2.8f) { return Entry; }
    float Exit = std::numeric_limits<float>::infinity();
    if (std::abs(To.Y) >= Mouth && To.Y != From.Y)
    {
        Exit = (std::copysign(Mouth, To.Y) - From.Y) / (To.Y - From.Y);
    }
    if (EndHeight >= 2.8f && EndHeight > StartHeight)
    {
        Exit = std::min(Exit, (2.8f - StartHeight) / (EndHeight - StartHeight));
    }
    return Exit >= Entry && Exit <= 1.f && IsInsideCamp(From.InterpolateTo(To, Exit))
        ? Exit : std::numeric_limits<float>::infinity();
}

float FSportCourt::RestartRadius() { return CentreRadius; }
FPoint FSportCourt::ReturnPropulsorCentre(int Team, int Lane)
{
    return {-ReturnPropulsorDirection(Team) * 8.85254f, Lane == 0 ? -4.95f : 4.95f};
}

float FSportCourt::FirstReturnPropulsorEntry(FPoint From, FPoint To, int Team)
{
    const float Direction = ReturnPropulsorDirection(Team);
    float First = 2.f;
    if ((To.X - From.X) * Direction <= 0.f)
    {
        return First;
    }
    constexpr float HalfLength = 12.f / ReturnPropulsorUnitsPerMetre;
    constexpr float HalfWidth = 7.f / ReturnPropulsorUnitsPerMetre;
    for (int Lane = 0; Lane < 2; ++Lane)
    {
        const FPoint Centre = ReturnPropulsorCentre(Team, Lane);
        if (std::min(From.X, To.X) > Centre.X + HalfLength || std::max(From.X, To.X) < Centre.X - HalfLength ||
            std::min(From.Y, To.Y) > Centre.Y + HalfWidth || std::max(From.Y, To.Y) < Centre.Y - HalfWidth)
        {
            continue;
        }
        const float LocalScale = Direction * ReturnPropulsorUnitsPerMetre;
        First = FirstCrossing((From - Centre) * LocalScale, (To - Centre) * LocalScale, ReturnPropulsorOutline, true,
                              First, true);
    }
    return First;
}
float FSportCourt::AreaRadius() { return GoalAreaRadius; }
float FSportCourt::AreaCentreX() { return GoalAreaX; }

bool FSportCourt::EnemyCampEdge(FPoint Position, FPoint Previous, float AttackSide, FPoint& Contact, FPoint& Normal)
{
    if (Position.X * AttackSide < FirstCampX || !IsInsideCamp(Position)) { return false; }
    const float Crossing = AttackSide < 0.f
        ? FirstCrossing(Previous, Position, Camp0, false, 2.f)
        : FirstCrossing(Previous, Position, Camp1, false, 2.f);
    const auto Sample = Crossing <= 1.f ? Previous.InterpolateTo(Position, Crossing) : Position;
    const auto* Line = AttackSide < 0.f ? Camp0 : Camp1;
    const size_t Count = AttackSide < 0.f ? std::size(Camp0) : std::size(Camp1);
    float Nearest = std::numeric_limits<float>::max();
    for (size_t I = 1; I < Count; ++I)
    {
        const auto Tangent = Line[I] - Line[I - 1];
        const float LengthSquared = Tangent.LengthSquared();
        if (LengthSquared <= .000001f) { continue; }
        const float Along = std::clamp((Sample - Line[I - 1]).Dot(Tangent) / LengthSquared, 0.f, 1.f);
        const auto Point = Line[I - 1] + Tangent * Along;
        const float Distance = (Sample - Point).LengthSquared();
        if (Distance >= Nearest) { continue; }
        Contact = Point;
        Normal = FPoint{Tangent.Y, -Tangent.X} * (1.f / std::sqrt(LengthSquared));
        Nearest = Distance;
    }
    return Nearest < std::numeric_limits<float>::max();
}

float FSportCourt::Width() { return PitchWidth; }
float FSportCourt::Height() { return PitchHeight; }
float FSportCourt::GoalLine() { return GoalLineX; }
float FSportCourt::GoalHalfWidth() { return NetHalfWidth; }
float FSportCourt::CollectionDelay(float ImpactY)
{
    const int Lane = std::clamp(4 + static_cast<int>(std::nearbyint(-ImpactY * 1.5f)), 0, 8);
    return CollectionTimes[Lane];
}

bool FSportCourt::AcceptsBlast(FPoint Position)
{
    return !IsInsideCamp(Position) && InsideRail(Position);
}

static float CampEdgeAt(FPoint Position)
{
    const auto* Points = Position.X < 0.f ? Camp0 : Camp1;
    const auto Count = Position.X < 0.f ? std::size(Camp0) : std::size(Camp1);
    float Edge = GoalLineX;
    for (size_t I = 1; I < Count; ++I)
    {
        const auto A = Points[I - 1], B = Points[I];
        if ((A.Y > Position.Y) != (B.Y > Position.Y))
        {
            Edge = std::abs(A.X + (B.X - A.X) * ((Position.Y - A.Y) / (B.Y - A.Y)));
            break;
        }
    }
    return Edge;
}

bool FSportCourt::IsInsideCamp(FPoint Position)
{
    return std::abs(Position.X) >= FirstCampX && std::abs(Position.X) >= CampEdgeAt(Position);
}

FPoint FSportCourt::OutsideCamps(FPoint Position, float Margin, bool AllowTunnel)
{
    if (std::abs(Position.X) + Margin < FirstCampX || (AllowTunnel && !InsideRail(Position))) { return Position; }
    float Edge = CampEdgeAt(Position);
    if (Margin > 0.f)
    {
        Edge = std::min({Edge, CampEdgeAt({Position.X, Position.Y - Margin}), CampEdgeAt({Position.X, Position.Y + Margin})});
    }
    Position.X = std::copysign(std::min(std::abs(Position.X), Edge - Margin), Position.X);
    return Position;
}

float FSportCourt::FirstShotContact(FPoint From, FPoint To)
{
    const float Free = std::numeric_limits<float>::infinity();
    if (std::max({std::abs(From.X), std::abs(From.Y), std::abs(To.X), std::abs(To.Y)}) < ClearSquare) { return Free; }
    if (!InsideRail(From)) { return 0.f; }
    const float Camp = FirstCampEntry(From, To);
    return Camp == 0.f ? 0.f : FirstCrossing(From, To, InnerRail, true, Camp);
}

float FSportCourt::FirstCampEntry(FPoint From, FPoint To)
{
    float First = std::numeric_limits<float>::infinity();
    if (std::max(std::abs(From.X), std::abs(To.X)) < FirstCampX) { return First; }
    if (IsInsideCamp(From)) { return 0.f; }
    First = FirstCrossing(From, To, Camp0, false, First);
    return FirstCrossing(From, To, Camp1, false, First);
}
}
