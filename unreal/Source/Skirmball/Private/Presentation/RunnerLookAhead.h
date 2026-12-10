#pragma once
#include "CoreMinimal.h"

class FRunnerLookAhead
{
public:
    FVector2D Advance(int Seat, FVector2D Stick, FVector2D Velocity, bool Interrupted, float Seconds);
private:
    int Player = INDEX_NONE;
    FVector2D Heading = FVector2D::ZeroVector, Candidate = FVector2D::ZeroVector, Offset = FVector2D::ZeroVector;
    float CandidateAge = 0.f, IdleAge = 0.f, Distance = 0.f;
};
