#pragma once

#include "CoreMinimal.h"

struct FMatchView;
namespace Skirmball { struct FSportEmitter; }

// One sample supplies the ground shadow, airborne sprite and deployed mechanism.
struct FEmitterPresentation
{
    static FEmitterPresentation Sample(const Skirmball::FSportEmitter& Unit, float Fraction);
    static FEmitterPresentation Sample(const FMatchView& View, int Index);

    FVector2D Ground;
    float Flight, Age, Settling, Cooldown, Heading;
    int Owner;
    bool bMobile, bOffensive, bReleased;

    bool InFlight() const { return bReleased && Flight < 1.f; }
};
