#pragma once

#include "CoreMinimal.h"

class AHUD;
class FReferenceCollector;
class UAudioComponent;
class USoundWave;
namespace Skirmball
{
class FSportMatch;
}

class FMatchSound
{
  public:
    void Load(AHUD &Owner);
    void Update(AHUD &Owner, const Skirmball::FSportMatch &Match, bool Live);
    void Collect(FReferenceCollector &Collector);

  private:
    enum class ECue : uint8
    {
        Rifle,
        Dash,
        Blast,
        Contact,
        Goal,
        Gate,
        Neutral,
        Count
    };
    struct FVoiceGroup
    {
        TArray<TObjectPtr<USoundWave>> Variants;
        TArray<TObjectPtr<UAudioComponent>> Voices;
        int Sequence = 0;
        double ReadyAt = 0;
        float Gain = 1, Interval = 0;
    };
    void Play(ECue Cue, double Now, float Level, float Pan, const AHUD &Owner);
    FVoiceGroup Groups[static_cast<int>(ECue::Count)];
    TObjectPtr<UAudioComponent> Crowd;
    bool Dashing[8]{}, WasLive = false;
    float PreviousShotAge[8]{};
    int PreviousCarrier = -1, PreviousFleet = 0, PreviousGoals = 0;
    int64 LastEffectTick = -1;
    uint32 PreviousTick = 0;
};
