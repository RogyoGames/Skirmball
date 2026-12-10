#include "ArenaHud.h"
#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "../Network/MatchState.h"
#include "UnrealClient.h"

void AArenaHud::CaptureLocker(const FMatchFrame& Frame)
{
    if (LockerCaptureStage >= 4 || FScreenshotRequest::IsScreenshotRequested()) { return; }
    const float Aspect = Camera.Viewport().X / Camera.Viewport().Y;
    const float Home = Camera.RoomCell(0).Area / Aspect, Away = Camera.RoomCell(1).Area / Aspect;
    const bool Inside = Home > .09f || Away > .09f;
    const bool Purchased = (Home > .09f && Frame.SoldHome) || (Away > .09f && Frame.SoldAway);
    if ((LockerCaptureStage == 1 && !Inside) || (LockerCaptureStage == 2 && !Purchased) ||
        (LockerCaptureStage == 3 && (Home > 0.f || Away > 0.f))) { return; }
    const auto Filename = FString::Printf(TEXT("%s-%d.png"), *LockerReviewPath, LockerCaptureStage);
    FScreenshotRequest::RequestScreenshot(Filename, false, false);
    UE_LOG(LogTemp, Display, TEXT("Skirmball locker image stage=%d tick=%u home_share=%.5f away_share=%.5f"),
           LockerCaptureStage, Frame.Tick, Home, Away);
    ++LockerCaptureStage;
}
#endif
