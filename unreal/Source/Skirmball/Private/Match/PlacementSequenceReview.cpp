#include "PlacementSequenceReview.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "../Presentation/EmitterPresentation.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
constexpr Skirmball::ECapacity Tools[] = {Skirmball::ECapacity::Grenade, Skirmball::ECapacity::Turret, Skirmball::ECapacity::Drone};
constexpr float CaptureSeconds[] = {.45f, .71f, .79f, .89f, 1.01f, 1.13f, 1.33f, 1.65f};
constexpr const TCHAR* ToolNames[] = {TEXT("Grenade"), TEXT("Turret"), TEXT("Drone")};
}

void FPlacementSequenceReview::Configure()
{
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballPlacementSequence="), Directory);
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballPlacementCaptureOffsetMs="), CaptureOffsetMs);
    CaptureOffsetMs = FMath::Clamp(CaptureOffsetMs, -25.f, 25.f);
}

void FPlacementSequenceReview::Drive(Skirmball::FSportMatch& Match, Skirmball::FMatchPreparation& Setup,
    std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands)
{
    Commands = {};
    const int32 Tool = FMath::Min(2, int32(Match.ElapsedSeconds()) / 2);
    if (Tool != CurrentTool)
    {
        CurrentTool = Tool;
        Match.Transport(0, {-3.f, -2.f}, false);
        Setup.Kits[0][0].ReplaceStarting(Tools[Tool]);
        Match.ApplyPreparation(Setup);
    }
    const float Phase = Match.ElapsedSeconds() - Tool * 2.f;
    auto& Input = Commands[0];
    Input.Aim = Phase < .60f ? Skirmball::FPoint{1.f, 0.f} : Skirmball::FPoint{};
    const bool bAim = Phase >= .15f;
    Input.Focus = bAim ? 255 : 0;
    Input.FocusPressed = bAim && !bAiming;
    bAiming = bAim;
    const bool bFire = Phase >= .68f && Phase < .76f;
    Input.Held = bFire ? Skirmball::Fire : 0;
    Input.Pressed = bFire && !bFireHeld ? Skirmball::Fire : 0;
    Input.Released = bFireHeld && !bFire ? Skirmball::Fire : 0;
    bFireHeld = bFire;
}

void FPlacementSequenceReview::Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre, float Fraction)
{
    constexpr int Stages = UE_ARRAY_COUNT(CaptureSeconds);
    if (!IsActive() || NextImage >= Stages * UE_ARRAY_COUNT(Tools) || FScreenshotRequest::IsScreenshotRequested()) { return; }
    const int32 Tool = NextImage / Stages, Phase = NextImage % Stages;
    if (Match.ElapsedSeconds() < Tool * 2.f + CaptureSeconds[Phase] + .001f * CaptureOffsetMs) { return; }
    const auto& Body = Match.Player(0);
    const FVector2D At = Origin + FVector2D(Body.Position.X, -Body.Position.Y) * PixelsPerMetre;
    const FString Name = FString::Printf(TEXT("place-%s-%d"), ToolNames[Tool], Phase);
    UE_LOG(LogTemp, Display, TEXT("Skirmball placement image=%s time=%.5f tool=%d shots=%d x=%.3f y=%.3f scale=%.4f"),
        *Name, Match.ElapsedSeconds(), int(Body.Kit.Active()), Match.NumShots(), At.X, At.Y, PixelsPerMetre);
    for (int I = 0; I < Match.NumEmitters(); ++I)
    {
        const auto E = FEmitterPresentation::Sample(Match.Emitter(I), Fraction);
        if (!E.bReleased || E.bMobile != (Tool == 2)) { continue; }
        const FVector2D Ground = Origin + FVector2D(E.Ground.X, -E.Ground.Y) * PixelsPerMetre;
        UE_LOG(LogTemp, Display, TEXT("Skirmball placement device=%s ground_x=%.3f ground_y=%.3f flight=%.5f"),
            *Name, Ground.X, Ground.Y, E.Flight);
    }
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory, Name + TEXT(".png")), false, false);
    ++NextImage;
}
#endif
