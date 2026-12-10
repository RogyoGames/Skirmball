#pragma once
#include "CoreMinimal.h"
#include "PortalPartition.h"
#include "RunnerLookAhead.h"

class UGameInstance;
struct FMatchView;

class FMatchCamera
{
public:
    void Update(UGameInstance* Game, const FMatchView& MatchView, FVector2D Screen, float Seconds);
    FVector2D ScreenToCourt(FVector2D Pixel) const;
    FVector2D Origin() const { return ScreenOrigin; }
    float Scale() const { return PixelsPerMeter; }
    bool Shows(FVector2D Position, bool InLocker, int Team) const
    {
        return (InLocker && Occupied[Team]) || (bField && FieldBounds.IsInsideOrOn(Position));
    }
    bool FieldVisible() const { return bField; }
    bool ShowsOnPitch(const FBox2D& Bounds) const { return bField && FieldBounds.Intersect(Bounds); }
    const Skirmball::FBroadcastCell& RoomCell(int Team) const { return Partition.Room(Team); }
    FVector2D RoomOrigin(int Team) const { return Indoor[Team].Origin; }
    float RoomScale(int Team) const { return Indoor[Team].Scale; }
    FVector2D Viewport() const { return ViewSize; }
    bool Occupied[2] {};
private:
    struct FIndoorView
    {
        FVector2D Focus = FVector2D::ZeroVector, Extent = FVector2D::ZeroVector, Origin = FVector2D::ZeroVector;
        float Scale = 1.f;
        bool bTracked = false;
    };
    void FrameRoom(int Team, FBox2D Shoppers, int TeamSize, float Seconds);
    Skirmball::FPortalPartition Partition;
    FIndoorView Indoor[2];
    FRunnerLookAhead Runners[4];
    FVector2D FrameMin = FVector2D::ZeroVector, FrameMax = FVector2D::ZeroVector, ViewSize = FVector2D::ZeroVector;
    FVector2D LeadPan = FVector2D::ZeroVector, ExitPoint = FVector2D::ZeroVector;
    float ExtraZoom = 0.f;
    uint16 ExitTick = 0;
    bool bFramed = false, bHasExit = false;
    FVector2D ScreenOrigin = FVector2D::ZeroVector;
    float PixelsPerMeter = 1.f;
    bool bField = true;
    FBox2D FieldBounds {ForceInit};
};
