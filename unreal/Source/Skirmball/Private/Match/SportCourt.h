#pragma once
#include "ArenaGeometry.h"

namespace Skirmball
{
class FSportCourt
{
public:
    static FPoint Clip(FPoint Point, float Radius);
    static FPoint Constrain(FPoint Point, float Radius);
    static FPoint ConstrainRunner(FPoint Previous, FPoint Target, int Team, bool Carrying);
    static bool Blocked(FPoint From, FPoint To, float Clearance = 0);
    static FPoint SteerAroundCover(FPoint From, FPoint To);
    static float FirstCoverContact(FPoint From, FPoint To, float Radius, FPoint& Outward);
    static int WallCount();
    static float WallRadius(int Wall);
    static float WallLength(int Wall);
    static float NearestWall(int Wall, FPoint Position, FPoint& Nearest, float& Station);
    static FPoint WallAt(int Wall, float Station, FPoint& Tangent);
    static FPoint Gate(int Index);
    static FPoint TunnelEnd(int Gate);
    static FPoint NearestHomeStation(FPoint Position, int Team);
    static FPoint RecoveryPoint(FPoint Position, int Team);
    static float End();
    static FPoint Inward(int Index);
    static bool NearHomeStation(FPoint Position, int Team);
    static float Width();
    static float Height();
    static float GoalLine();
    static float RestartRadius();
    static constexpr float ReturnPropulsorUnitsPerMetre = 9.f;
    static constexpr float ReturnPropulsorExitClearance = 1.f;
    // The flush plate's outline in its drawing units, facing positive X.
    static constexpr FPoint ReturnPropulsorOutline[] = {{-10.5f, -7}, {5.5f, -7},   {7.4f, -6.2f}, {12, -1.8f},
                                                        {12, 1.8f},   {7.4f, 6.2f}, {5.5f, 7},     {-10.5f, 7},
                                                        {-12, 5.5f},  {-12, -5.5f}};
    static constexpr float ReturnPropulsorDirection(int Team)
    {
        return Team == 0 ? -1.f : 1.f;
    }
    static FPoint ReturnPropulsorCentre(int Team, int Lane);
    static float FirstReturnPropulsorEntry(FPoint From, FPoint To, int Team);
    static float AreaRadius();
    static float AreaCentreX();
    static bool EnemyCampEdge(FPoint Position, FPoint Previous, float AttackSide, FPoint& Contact, FPoint& Normal);
    static float GoalHalfWidth();
    static float CollectionDelay(float ImpactY);
    static bool IsInsideCamp(FPoint Position);
    static FPoint OutsideCamps(FPoint Position, float Margin, bool AllowTunnel = false);
    static bool AcceptsBlast(FPoint Position);
    static float FirstCampEntry(FPoint From, FPoint To);
    static float FirstShotContact(FPoint From, FPoint To);
    static float BallCampExit(FPoint From, FPoint To, float StartHeight, float EndHeight, float Radius);
};
}
