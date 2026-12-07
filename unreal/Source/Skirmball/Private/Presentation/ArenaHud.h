#pragma once

#include "GameFramework/HUD.h"
#include "ChallengerDrawing.h"
#include "FleetDrawing.h"
#include "DisplayProbe.h"
#include "ArenaHud.generated.h"

UCLASS()
class AArenaHud : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    static void AddReferencedObjects(UObject* Object, FReferenceCollector& Collector);
private:
    TSharedPtr<FChallengerDrawing> Drawing;
    FDisplayProbe Probe;
    FFleetDrawing Fleet;
    FVector2D BallSockets[8] {};
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> RigTextures;
    UTexture2D* LoadArt(const TCHAR* Filename);
    UPROPERTY() TObjectPtr<UTexture2D> Court;
    UPROPERTY() TObjectPtr<UTexture2D> Challenger;
    UPROPERTY() TObjectPtr<UTexture2D> Ball;
    UPROPERTY() TObjectPtr<UTexture2D> Hatch;
    UPROPERTY() TObjectPtr<UTexture2D> Markings;
};
