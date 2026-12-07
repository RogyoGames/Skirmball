#pragma once
#include "CoreMinimal.h"

class AHUD;
class FReferenceCollector;
class FMatchCamera;
class UTexture2D;
struct FMatchFrame;

class FLockerDrawing
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void Draw(AHUD& Hud, const FMatchCamera& Camera, const FMatchFrame& Frame,
        const TArray<TObjectPtr<UTexture2D>>& Players) const;
private:
    TArray<TObjectPtr<UTexture2D>> Rooms;
    TObjectPtr<UTexture2D> Terminal;
};
