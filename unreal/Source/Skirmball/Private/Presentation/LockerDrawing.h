#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class AHUD;
class FReferenceCollector;
class FMatchCamera;
class FChallengerMarkers;
class FStadiumDrawing;
class UTextureRenderTarget2D;
class UCanvas;
class UTexture2D;
struct FMatchFrame;
namespace Skirmball { class FLockerRoom; }

class FLockerDrawing
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void DrawOnPitch(AHUD& Hud, const FMatchCamera& Camera, const FMatchFrame& Frame, UTexture2D* CapacityIcons) const;
    void DrawPartitions(AHUD& Hud, UCanvas& Main, UCanvas* Debug, const FMatchCamera& Camera, const FMatchFrame& Frame,
                        const TArray<TObjectPtr<UTexture2D>>& Players, UTexture2D* CapacityIcons,
                        TConstArrayView<FVector2D> Positions, const FStadiumDrawing& Stadium, const FChallengerMarkers& Markers,
                        TConstArrayView<int> LocalSlots, TConstArrayView<float> Recovery, float StatusDiameter);
private:
    void DrawRoom(AHUD& Hud, const FMatchFrame& Frame, const Skirmball::FLockerRoom& Layout, int Team,
                  FVector2D Center, double Scale, UTexture2D* CapacityIcons) const;
    TArray<TObjectPtr<UTexture2D>> Rooms;
    TObjectPtr<UTexture2D> Terminal;
    TObjectPtr<UTextureRenderTarget2D> RoomTargets[2];
};
