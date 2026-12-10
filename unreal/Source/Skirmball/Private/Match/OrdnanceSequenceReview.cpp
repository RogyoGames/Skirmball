#include "OrdnanceSequenceReview.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FOrdnanceSequenceReview::Configure()
{
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballOrdnanceSequence="), Directory);
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballCaptureOffsetMs="), CaptureOffsetMs);
    CaptureOffsetMs = FMath::Clamp(CaptureOffsetMs, -25.f, 25.f);
}

void FOrdnanceSequenceReview::Drive(Skirmball::FSportMatch& Match)
{
    Match.Transport(0, {-3.f, -2.f}, false);
    if (bFired || Match.ElapsedSeconds() < 4.f) { return; }
    bFired = true;
    constexpr int PlayerStyles[] = {0, 1, 2, 5, 8, 6};
    constexpr float NeutralRadii[] = {.1305f, .2115f, .261f};
    for (int Team = 0; Team < 2; ++Team)
    {
        for (int Row = 0; Row < UE_ARRAY_COUNT(PlayerStyles); ++Row)
        {
            Match.Fire({(Team - 1) * 3.f, 3.4f - Row * 1.15f}, {.05f, 0.f}, Team, 3.f, PlayerStyles[Row], .19f);
        }
    }
    for (int Row = 0; Row < UE_ARRAY_COUNT(NeutralRadii); ++Row)
    {
        Match.Fire({3.f, 3.4f - Row * 1.15f}, {.05f, 0.f}, -1, 3.f, Row == 1 ? 4 : 3, NeutralRadii[Row]);
    }
    Match.Fire({-28.f, -6.5f}, {9.f, 0.f}, 0, 3.f, 0, .19f);
    Match.Fire({-28.f, -8.f}, {9.f, 0.f}, -1, 3.f, 4, .22f);
    Match.WarnArtillery({3.f, -.65f}, {4.f, -.65f}, 0);
}

void FOrdnanceSequenceReview::Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre)
{
    constexpr float Times[] = {4.12f, 6.96f, 7.08f, 7.20f, 7.32f, 7.43f};
    if (!IsActive() || NextImage >= UE_ARRAY_COUNT(Times) || Match.ElapsedSeconds() < Times[NextImage] + CaptureOffsetMs * .001f ||
        FScreenshotRequest::IsScreenshotRequested()) { return; }
    const FString Name = NextImage ? FString::Printf(TEXT("expiry-%d"), NextImage) : TEXT("owners");
    UE_LOG(LogTemp, Display, TEXT("Skirmball ordnance sequence image=%s time=%.5f origin=%.3f,%.3f scale=%.4f live=%d fading=%d"),
        *Name, Match.ElapsedSeconds(), Origin.X, Origin.Y, PixelsPerMetre, Match.NumShots(), int(Match.ExpiringShots().size()));
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory, Name + TEXT(".png")), false, false);
    ++NextImage;
}
#endif
