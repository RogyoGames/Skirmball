#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class AHUD;
class FReferenceCollector;
class UAudioComponent;
class USoundWave;
struct FMatchFrame;

class FMatchSound
{
  public:
    void Load(AHUD &Owner);
    void Update(AHUD& Owner, const FMatchFrame& Frame, int DisplayedCarrier, uint8 DashMask, bool Live);
    bool IsMuted() const { return bMuted; }
    void Toggle();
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
        Rapid,
        Heavy,
        Plasma,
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
    bool WasLive = false, bMuted = false, bInitialized = false;
    int PreviousCarrier = -1, PreviousFleet = 0, PreviousGoals = 0;
    uint32 PreviousTick = 0;
    uint8 PreviousDashes = 0;
};
