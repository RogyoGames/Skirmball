#pragma once

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "SportMatch.h"
#include "CoreMinimal.h"

class FEquipmentSequenceReview
{
public:
    void Configure();
    bool IsActive() const { return !Directory.IsEmpty(); }
    void Drive(Skirmball::FSportMatch& Match, Skirmball::FMatchPreparation& Setup,
               std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands);
    void Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre);
private:
    FString Directory;
    int32 CurrentItem = -1;
    int32 NextImage = 0;
    bool bActivated = false;
};
#endif
