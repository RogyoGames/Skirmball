#pragma once
#include "CoreMinimal.h"
#include "OwnerMovement.generated.h"

namespace Skirmball { struct FChallenger; }

// A single authoritative correction for this controller. Its receipt and movement state travel together.
USTRUCT()
struct FOwnerMovement
{
    GENERATED_BODY()
    UPROPERTY() uint32 Tick = 0;
    UPROPERTY() uint32 Receipt = 0;
    UPROPERTY() FIntPoint Position = FIntPoint::ZeroValue;
    UPROPERTY() FIntPoint Velocity = FIntPoint::ZeroValue;
    UPROPERTY() int16 Facing = 0;
    UPROPERTY() int16 Sight = 0;
    UPROPERTY() int16 DashDirection = 0;
    UPROPERTY() int16 CoverStation = 0;
    UPROPERTY() int8 Cover = -1;
    UPROPERTY() int8 CoverSide = 0;
    UPROPERTY() int8 CoverExit = 0;
    UPROPERTY() uint8 Exposure = 0;
    UPROPERTY() uint8 DashChain = 0;
    UPROPERTY() uint16 DashRemaining = 0;
    UPROPERTY() uint16 DashSpeed = 1780;
    UPROPERTY() uint16 DashCooldown = 0;
    UPROPERTY() uint16 DashWindow = 0;
    UPROPERTY() uint16 DashTravel = 0;
    UPROPERTY() uint16 Boost = 0;
    UPROPERTY() uint16 RecoilRemaining = 0;
    UPROPERTY() uint16 RecoilScale = 0;
    UPROPERTY() int16 RecoilDirection = 0;
    UPROPERTY()
    int16 CentreJumpExit = 0;
    UPROPERTY()
    uint8 CentreJumpSteps = 0;
    UPROPERTY() uint8 Flags = 0;
    UPROPERTY() uint8 Focus = 0;
    UPROPERTY() int8 MoveX = 0;
    UPROPERTY() int8 MoveY = 0;

    bool NetSerialize(FArchive& Archive, UPackageMap* Map, bool& Success);
    void Capture(uint32 At, uint32 Sequence, const Skirmball::FChallenger& Body, bool HasBall, bool Finished);
    void Restore(Skirmball::FChallenger& Body) const;
    bool Carrying() const { return (Flags & 1) != 0; }
    bool CanMove() const { return (Flags & 2) != 0; }
};

template<>
struct TStructOpsTypeTraits<FOwnerMovement> : TStructOpsTypeTraitsBase2<FOwnerMovement>
{
    enum { WithNetSerializer = true };
};
