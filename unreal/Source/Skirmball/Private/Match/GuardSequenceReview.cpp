#include "GuardSequenceReview.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FGuardSequenceReview::Configure()
{
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballGuardSequence="), Directory);
}

void FGuardSequenceReview::Drive(const Skirmball::FSportMatch& Match,
    std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands)
{
    Commands = {};
    const float Seconds = Match.ElapsedSeconds();
    const bool bGuard = Seconds >= 4.f && Seconds < 7.f;
    auto& Input = Commands[0];
    Input.Held = bGuard ? Skirmball::Through : 0;
    if (bGuard && !bHeld) { Input.Pressed = Skirmball::Through; }
    if (!bGuard && bHeld) { Input.Released = Skirmball::Through; }
    bHeld = bGuard;
}

void FGuardSequenceReview::Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre)
{
    if (!IsActive() || NextImage >= 3 || FScreenshotRequest::IsScreenshotRequested() ||
        Match.ElapsedSeconds() < 3.f + 2.5f * NextImage) { return; }
    const auto& Player = Match.Player(0);
    const FVector2D At = Origin + FVector2D(Player.Position.X, -Player.Position.Y) * PixelsPerMetre;
    UE_LOG(LogTemp, Display, TEXT("Skirmball guard image=%d time=%.5f active=%d x=%.3f y=%.3f scale=%.4f"),
        NextImage, Match.ElapsedSeconds(), Player.bGuard, At.X, At.Y, PixelsPerMetre);
    const FString Name = FString::Printf(TEXT("guard-%d.png"), NextImage++);
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory, Name), false, false);
}
#endif
