#include "ArenaHud.h"
#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "../Network/MatchState.h"
#include "EmitterPresentation.h"
#include "Misc/App.h"
#include "UnrealClient.h"

void AArenaHud::CaptureOrdnance(const FMatchView& Display)
{
    if (OrdnanceCaptureStage >= 3 || FScreenshotRequest::IsScreenshotRequested()) { return; }
    const auto& Frame = Display.From;
    const auto Kind = OrdnanceCaptureStage == 2 ? FCourtCue::ArtilleryLanding : FCourtCue::ArtilleryWarning;
    const auto* Sample = Frame.Cues.FindByPredicate([&](const FCourtCue& Cue) { return Cue.Kind == Kind && Cue.Value == 1; });
    if (!Sample) { return; }
    const float Age = Display.Age(Sample->Born);
    if (Age < (OrdnanceCaptureStage == 0 ? .10f : OrdnanceCaptureStage == 1 ? .55f : .07f)) { return; }
    const auto Name = FString::Printf(TEXT("%s-%d.png"), *OrdnanceReviewPath, OrdnanceCaptureStage);
    FScreenshotRequest::RequestScreenshot(Name, false, false);
    const auto Origin = Camera.Origin();
    UE_LOG(LogTemp, Display, TEXT("Skirmball ordnance image stage=%d tick=%u age=%.3f origin=%.3f,%.3f scale=%.4f"),
        OrdnanceCaptureStage, Frame.Tick, Age, Origin.X, Origin.Y, Camera.Scale());
    ++OrdnanceCaptureStage;
}
void AArenaHud::CaptureDeployments(const FMatchView& View)
{
    if (CapturedDeployments == 15 || !FApp::HasFocus() || FScreenshotRequest::IsScreenshotRequested()) { return; }
    for (int Index = 0; Index < View.From.Emitters.Num(); ++Index)
    {
        const auto Device = FEmitterPresentation::Sample(View, Index);
        if (Device.Owner != 1 || !Device.bReleased) { continue; }
        const bool bAir = Device.InFlight();
        if (bAir ? (Device.Flight < .28f || Device.Flight > .72f) : Device.Settling < .45f) { continue; }
        const int Stage = (Device.bMobile ? 2 : 0) + (bAir ? 0 : 1);
        const uint8 Bit = 1u << Stage;
        if (CapturedDeployments & Bit) { continue; }
        const auto Ground = Camera.Origin() + FVector2D(Device.Ground.X, -Device.Ground.Y) * Camera.Scale();
        const auto Name = FString::Printf(TEXT("%s-device-%d.png"), *OrdnanceReviewPath, Stage);
        FScreenshotRequest::RequestScreenshot(Name, false, false);
        UE_LOG(LogTemp, Display, TEXT("Skirmball opposing device stage=%d tick=%u born=%u ground=%.3f,%.3f flight=%.5f scale=%.4f"),
            Stage, View.From.Tick, uint32(View.From.Emitters[Index].Born), Ground.X, Ground.Y, Device.Flight, Camera.Scale());
        CapturedDeployments |= Bit;
        break;
    }
}
#endif
