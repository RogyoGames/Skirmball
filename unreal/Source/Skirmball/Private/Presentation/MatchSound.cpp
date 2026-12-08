#include "MatchSound.h"

#include "../Match/SportMatch.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundWave.h"
#include "UObject/GCObject.h"

namespace
{
USoundWave *Wave(const TCHAR *Key)
{
    const FString Name(Key);
    return LoadObject<USoundWave>(nullptr, *(TEXT("/Game/StadiumSound/") + Name + TEXT(".") + Name));
}

UAudioComponent *Voice(AHUD &Owner, bool Spatial)
{
    auto *Component = NewObject<UAudioComponent>(&Owner);
    Component->bAutoActivate = false;
    Component->bAutoDestroy = false;
    Component->bAllowSpatialization = Spatial;
    if (Spatial)
    {
        FSoundAttenuationSettings Settings;
        Settings.bAttenuate = false;
        Settings.bSpatialize = true;
        Settings.bEnableOcclusion = false;
        Settings.bEnableListenerFocus = false;
        Settings.bEnableReverbSend = false;
        Component->SetAttenuationOverrides(Settings);
    }
    Owner.AddInstanceComponent(Component);
    Component->RegisterComponent();
    return Component;
}
} // namespace

void FMatchSound::Load(AHUD &Owner)
{
    if (!Owner.GetWorld()->AllowAudioPlayback())
    {
        return;
    }
    Crowd = Voice(Owner, false);
    Crowd->SetSound(Wave(TEXT("stands")));
    Crowd->SetVolumeMultiplier(.07f);
    Crowd->Play();
    const auto Configure = [&](ECue Cue, const TCHAR *Key, int Variants, int Voices, float Gain, float Interval) {
        auto &Group = Groups[static_cast<int>(Cue)];
        Group.Gain = Gain;
        Group.Interval = Interval;
        for (int I = 0; I < Variants; ++I)
        {
            const FString Name = Variants == 1 ? FString(Key) : FString::Printf(TEXT("%s_%d"), Key, I + 1);
            Group.Variants.Add(Wave(*Name));
        }
        for (int I = 0; I < Voices; ++I)
        {
            Group.Voices.Add(Voice(Owner, Cue != ECue::Goal));
        }
    };
    Configure(ECue::Rifle, TEXT("rifle"), 3, 4, .32f, .048f);
    Configure(ECue::Dash, TEXT("dash"), 1, 2, .26f, .13f);
    Configure(ECue::Blast, TEXT("salvo"), 1, 2, .33f, .2f);
    Configure(ECue::Contact, TEXT("armor"), 3, 2, .17f, .08f);
    Configure(ECue::Goal, TEXT("crowd_swell"), 1, 1, .6f, 1.f);
    Configure(ECue::Gate, TEXT("gate"), 1, 1, .26f, .5f);
    Configure(ECue::Neutral, TEXT("plasma"), 1, 2, .18f, .3f);
}

void FMatchSound::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObject(Crowd);
    for (auto &Group : Groups)
    {
        Collector.AddReferencedObjects(Group.Variants);
        Collector.AddReferencedObjects(Group.Voices);
    }
}

void FMatchSound::Play(ECue Cue, double Now, float Level, float Pan, const AHUD &Owner)
{
    auto &Group = Groups[static_cast<int>(Cue)];
    if (Now < Group.ReadyAt || Group.Voices.IsEmpty())
    {
        return;
    }
    auto *Component = Group.Voices[Group.Sequence % Group.Voices.Num()].Get();
    auto *Sound = Group.Variants[Group.Sequence % Group.Variants.Num()].Get();
    if (!Sound || Component->IsPlaying())
    {
        return;
    }
    if (const auto *Controller = Owner.GetOwningPlayerController(); Component->bAllowSpatialization && Controller)
    {
        FVector At, Front, Right;
        Controller->GetAudioListenerPosition(At, Front, Right);
        const float Angle = FMath::DegreesToRadians(30.f) * Pan;
        Component->SetWorldLocation(At + (Front * FMath::Cos(Angle) + Right * FMath::Sin(Angle)) * 100.f);
    }
    Component->SetSound(Sound);
    Component->SetPitchMultiplier(1.f + ((Group.Sequence * 3 % 5) - 2) * .013f);
    Component->SetVolumeMultiplier(Group.Gain * Level);
    Component->Play();
    Group.Sequence = (Group.Sequence + 1) % 600;
    Group.ReadyAt = Now + Group.Interval;
}

void FMatchSound::Update(AHUD &Owner, const Skirmball::FSportMatch &Match, bool Live)
{
    if (!Crowd)
    {
        return;
    }
    const auto Now = Owner.GetWorld()->GetAudioTimeSeconds();
    if (PreviousTick > Match.Tick())
    {
        LastEffectTick = -1;
        PreviousCarrier = -1;
        PreviousGoals = PreviousFleet = 0;
        FMemory::Memzero(PreviousShotAge);
        FMemory::Memzero(Dashing);
    }
    PreviousTick = Match.Tick();
    const int Goals = Match.Score(0) + Match.Score(1);
    if (Goals > PreviousGoals)
    {
        Play(ECue::Goal, Now, 1, 0, Owner);
    }
    PreviousGoals = Goals;
    if (Live != WasLive)
    {
        Crowd->SetVolumeMultiplier(Live ? .15f : .07f);
        WasLive = Live;
    }
    if (!Live)
    {
        return;
    }
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        const auto &P = Match.Player(I);
        const float Pan = FMath::Clamp(P.Position.X / 45.f, -.75f, .75f);
        if (P.WeaponAge < PreviousShotAge[I])
        {
            Play(ECue::Rifle, Now, .8f, Pan, Owner);
        }
        PreviousShotAge[I] = P.WeaponAge;
        if (P.DashSeconds > 0 && !Dashing[I])
        {
            Play(ECue::Dash, Now, 1, Pan, Owner);
        }
        Dashing[I] = P.DashSeconds > 0;
    }
    if (Match.Ball().Carrier != PreviousCarrier)
    {
        Play(ECue::Contact, Now, .65f, 0, Owner);
    }
    PreviousCarrier = Match.Ball().Carrier;
    if (Match.Fleet().Count() > PreviousFleet)
    {
        Play(ECue::Gate, Now, .85f, 0, Owner);
    }
    PreviousFleet = Match.Fleet().Count();
    for (int I = 0; I < Match.NumEffects(); ++I)
    {
        const auto &Effect = Match.Effect(I);
        if (Effect.Tick <= LastEffectTick)
        {
            continue;
        }
        Play(Effect.Kind ? ECue::Blast : ECue::Contact, Now, 1, FMath::Clamp(Effect.Position.X / 45.f, -.8f, .8f),
             Owner);
        LastEffectTick = Effect.Tick;
    }
    for (int I = 0; I < Match.Fleet().Count(); ++I)
    {
        const auto &Bot = Match.Fleet().Unit(I);
        if (Bot.ActionAge < .025f)
        {
            Play(ECue::Neutral, Now, .8f, FMath::Clamp(Bot.Position.X / 45.f, -.8f, .8f), Owner);
        }
    }
}
