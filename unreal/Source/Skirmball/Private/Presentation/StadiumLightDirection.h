#pragma once

#include "CoreMinimal.h"

struct FMatchFrame;

class FStadiumLightDirection
{
public:
    void Apply(float* Channels, const FMatchFrame& Frame, TConstArrayView<FVector2D> Positions, int Carrier,
               float Elapsed, float GoalAge, float FinishAge);
    float TravelSeconds() const { return ScoreTravel; }
    float VictoryStrength() const { return Victory; }
    FVector4f SurfaceCue() const { return CourtCue; }

private:
    struct FSpot
    {
        FVector2D Position = FVector2D::ZeroVector;
        float Gain = 0.f;
        void Follow(const FVector2D* Target, float Elapsed);
    };

    FSpot Spots[2];
    float ScoreTravel = 1.8f;
    float Victory = 0.f;
    FVector4f CourtCue{0.f, 0.f, 0.f, 0.f};
    uint32 LastGoal = 0;
    uint32 LastTick = 0;
    int LastScorer = -1;
};
