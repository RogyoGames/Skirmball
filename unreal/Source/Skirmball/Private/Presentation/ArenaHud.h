#pragma once

#include "GameFramework/HUD.h"
#include "ChallengerDrawing.h"
#include "ChallengerMarkers.h"
#include "FleetDrawing.h"
#include "DisplayProbe.h"
#include "MatchCamera.h"
#include "StadiumDrawing.h"
#include "BallDrawing.h"
#include "StadiumAudience.h"
#include "LockerDrawing.h"
#include "ArenaHud.generated.h"

UCLASS()
class AArenaHud : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    FVector2D ScreenToCourt(FVector2D Pixel) const { return Camera.ScreenToCourt(Pixel); }
    static void AddReferencedObjects(UObject* Object, FReferenceCollector& Collector);
private:
    TSharedPtr<FChallengerDrawing> Drawing;
    FDisplayProbe Probe;
#if !UE_BUILD_SHIPPING && !UE_SERVER
    FString MotionReviewPath;
    uint32 NextMotionCapture = 180;
    void CaptureMotion(uint32 Tick, FVector2D Corner, double Width, int Seat);
#endif
    FMatchCamera Camera;
    FChallengerMarkers Markers;
    FFleetDrawing Fleet;
    FStadiumDrawing Stadium;
    FStadiumAudience Audience;
    FLockerDrawing Lockers;
    FVector2D BallSockets[8] {};
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> RigTextures;
    UTexture2D* LoadArt(const TCHAR* Filename);
    UPROPERTY() TObjectPtr<UTexture2D> Court;
    UPROPERTY() TObjectPtr<UTexture2D> Challenger;
    FBallDrawing MatchBall;
    bool bDiagnostics = false;
    UPROPERTY() TObjectPtr<UTexture2D> Markings;
};
