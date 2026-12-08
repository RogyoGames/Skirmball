#pragma once
#include "CoreMinimal.h"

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
        return InLocker ? Occupied[Team] : bField && FieldBounds.IsInsideOrOn(Position);
    }
    bool FieldVisible() const { return bField; }
    FBox2D Locker[2] {FBox2D(ForceInit),FBox2D(ForceInit)};
    bool Occupied[2] {};
private:
    FVector2D TargetCenter = FVector2D::ZeroVector;
    FVector2D ScreenOrigin = FVector2D::ZeroVector;
    float HalfHeight = 42.f;
    float PixelsPerMeter = 1.f;
    bool bField = true;
    FBox2D FieldBounds {ForceInit};
};
