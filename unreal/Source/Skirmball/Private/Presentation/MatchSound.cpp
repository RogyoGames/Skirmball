#include "MatchSound.h"

#include "../Network/MatchFrame.h"
#include "../Match/StadiumFleet.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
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
    GConfig->GetBool(TEXT("Skirmball.Audio"), TEXT("Muted"), bMuted, GGameUserSettingsIni);
    if (!Owner.GetWorld()->AllowAudioPlayback())
    {
        return;
    }
    Crowd = Voice(Owner, false);
    Crowd->SetSound(Wave(TEXT("stands")));
    Crowd->SetVolumeMultiplier(.07f);
    Crowd->Play();
    Crowd->SetPaused(bMuted);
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
    Configure(ECue::Rapid, TEXT("rapid"), 2, 2, .25f, .12f);
    Configure(ECue::Heavy, TEXT("heavy"), 2, 2, .39f, .22f);
    Configure(ECue::Plasma, TEXT("plasma"), 1, 2, .36f, .45f);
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
    if (bMuted || Now < Group.ReadyAt || Group.Voices.IsEmpty())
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
#if !UE_BUILD_SHIPPING
    static const bool RecordVoices = FParse::Param(FCommandLine::Get(), TEXT("SkirmballAudioProbe"));
    if (RecordVoices)
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball voice sound=%s sequence=%d time=%.6f gain=%.4f pan=%.4f"),
            *Sound->GetName(), Group.Sequence, Now, Group.Gain * Level, Pan);
    }
#endif
    Group.Sequence = (Group.Sequence + 1) % 600;
    Group.ReadyAt = Now + Group.Interval;
}

void FMatchSound::Toggle()
{
    bMuted = !bMuted;
    if (Crowd) { Crowd->SetPaused(bMuted); }
    if (bMuted)
    {
        for (auto& Group : Groups)
        {
            for (auto& Voice : Group.Voices) { Voice->Stop(); }
        }
    }
    GConfig->SetBool(TEXT("Skirmball.Audio"), TEXT("Muted"), bMuted, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Skirmball audio muted=%d"), int(bMuted));
#endif
}

void FMatchSound::Update(AHUD& Owner, const FMatchFrame& Frame, int DisplayedCarrier, uint8 DashMask, bool Live)
{
    if (!Crowd) { return; }
    const double Now = Owner.GetWorld()->GetAudioTimeSeconds();
    const int Goals = Frame.Home + Frame.Away;
    if (Live != WasLive) { Crowd->SetVolumeMultiplier(Live ? .15f : .07f); }
    // A joining observer starts at the displayed state. Replay events only as the display clock crosses them.
    const bool SameMatch = bInitialized && WasLive && Live && Frame.Tick >= PreviousTick;
    const bool Continuous = SameMatch && Frame.Tick - PreviousTick < 60;
    if (SameMatch && Frame.Tick > PreviousTick && Goals > PreviousGoals)
    {
        // After a gap, cheer only if the confirmed goal is still being celebrated on this screen.
        const bool DuringGoal = Frame.LastGoal > PreviousTick && Frame.LastGoal <= Frame.Tick &&
            (Frame.bFinished ? Frame.LastGoal == Frame.FinishedAtTick && !Frame.ShowsResultAt(Frame.Tick)
                             : Frame.RestartStepsLeft > 0);
        if (Continuous || DuringGoal) { Play(ECue::Goal, Now, 1, 0, Owner); }
    }
    if (Continuous)
    {
        if (DisplayedCarrier != PreviousCarrier) { Play(ECue::Contact, Now, .65f, 0, Owner); }
        const uint8 StartingDashes = DashMask & ~PreviousDashes;
        for (int I = 0; StartingDashes && I < Frame.Players.Num(); ++I)
        {
            if (StartingDashes & (1u << I))
            {
                Play(ECue::Dash, Now, 1.f, FMath::Clamp(Frame.Players[I].X / 4500.f, -.75f, .75f), Owner);
            }
        }
    }
    if (Continuous && Frame.Tick != PreviousTick)
    {
        const auto Crossed = [&](uint16 Born) {
            return static_cast<uint16>(Frame.Tick - Born) < Frame.Tick - PreviousTick;
        };
        const auto Pan = [](int Centimetres) { return FMath::Clamp(Centimetres / 4500.f, -.8f, .8f); };
        if (Frame.Robots.Num() > PreviousFleet) { Play(ECue::Gate, Now, .85f, 0, Owner); }
        for (int I = 0; I < Frame.Players.Num(); ++I)
        {
            const float Stereo = FMath::Clamp(Frame.Players[I].X / 4500.f, -.75f, .75f);
            const auto& Gesture = Frame.Gestures[I];
            if ((Gesture.Effects & 8) && Crossed(Gesture.LastShot)) { Play(ECue::Rifle, Now, .8f, Stereo, Owner); }
        }
        for (const auto& Cue : Frame.Cues)
        {
            if (!Crossed(Cue.Born)) { continue; }
            if (Cue.Kind == FCourtCue::Blast || Cue.Kind == FCourtCue::ArtilleryLanding) { Play(ECue::Blast, Now, 1.f, Pan(Cue.At.X), Owner); }
            else if (Cue.Kind == FCourtCue::Impact || Cue.Kind == FCourtCue::CriticalImpact)
            {
                Play(ECue::Contact, Now, 1.f, Pan(Cue.At.X), Owner);
            }
        }
        for (int I = 0; I < Frame.RobotViews.Num(); ++I)
        {
            const FRobotAppearance& Robot = Frame.RobotViews[I];
            if (!Crossed(Robot.ActionTick)) { continue; }
            const float Stereo = Pan(Frame.Robots[I].X);
            switch (static_cast<Skirmball::EFleetRole>(Robot.Role))
            {
            case Skirmball::EFleetRole::Rapid: Play(ECue::Rapid, Now, 1.f, Stereo, Owner); break;
            case Skirmball::EFleetRole::Heavy: Play(ECue::Heavy, Now, 1.f, Stereo, Owner); break;
            case Skirmball::EFleetRole::Diffuser: Play(ECue::Plasma, Now, 1.f, Stereo, Owner); break;
            default: break;
            }
        }
    }
    PreviousDashes = DashMask;
    bInitialized = true;
    WasLive = Live;
    PreviousTick = Frame.Tick;
    PreviousGoals = Goals;
    PreviousFleet = Frame.Robots.Num();
    PreviousCarrier = DisplayedCarrier;
}
