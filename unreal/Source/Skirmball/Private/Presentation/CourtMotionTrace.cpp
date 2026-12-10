#include "CourtMotionTrace.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "MatchCamera.h"
#include "../Network/RemoteMatchHistory.h"
#include "HAL/FileManager.h"
#include "Serialization/Archive.h"

void FCourtMotionTrace::Sample(uint32 FrameIndex, const FMatchView& View, const FMatchCamera& Camera)
{
    FRange Range{FrameIndex, 0, 0};
    const auto Add = [&](uint32 Id, FVector2D At) {
        if (!Camera.Shows(At, false, 0)) { return false; }
        Points.AddElement({Id, float(At.X), float(At.Y)});
        return true;
    };
    for (int32 I = 0; I < View.From.RobotViews.Num(); ++I)
    {
        if (Add(View.From.RobotViews[I].Id, View.RobotPosition(I))) { ++Range.Robots; }
    }
    for (int32 I = 0; I < View.From.ShotViews.Num(); ++I)
    {
        const auto Sample = View.Projectile(I);
        const uint32 Id = View.From.ShotViews[I].Id;
        if (Sample.Opacity <= 0.f)
        {
            if (Camera.Shows(Sample.Ground, false, 0)) { HiddenShots.Add({FrameIndex, Id}); }
            continue;
        }
        if (Add(Id, Sample.Ground))
        {
            ++Range.Shots;
            ShotOpacities.Add(uint8(FMath::RoundToInt(FMath::Clamp(Sample.Opacity, 0.f, 1.f) * 255.f)));
        }
    }
    Ranges.Add(Range);
}

void FCourtMotionTrace::Reset()
{
    Ranges.Reset();
    Points.Empty();
    ShotOpacities.Reset();
    HiddenShots.Reset();
}

bool FCourtMotionTrace::Save(const FString& Path)
{
    static_assert(sizeof(FRange) == 12 && sizeof(FPoint) == 12 && sizeof(FHiddenShot) == 8);
    TUniquePtr<FArchive> Stream(IFileManager::Get().CreateFileWriter(*Path));
    if (!Stream || Ranges.IsEmpty()) { return false; }
    UE_LOG(LogTemp, Display, TEXT("Skirmball fleet flight lookahead ticks=%.0f"), Skirmball::RemoteShotMotion::HorizonTicks);
    uint32 Header[] = {0x334d4353u, uint32(Ranges.Num()), uint32(Points.Num()), uint32(HiddenShots.Num())};
    Stream->Serialize(Header, sizeof(Header));
    Stream->Serialize(Ranges.GetData(), int64(Ranges.Num()) * sizeof(FRange));
    for (const FPoint& Point : Points)
    {
        FPoint Sample = Point;
        Stream->Serialize(&Sample, sizeof(Sample));
    }
    if (!ShotOpacities.IsEmpty()) { Stream->Serialize(ShotOpacities.GetData(), ShotOpacities.Num()); }
    if (!HiddenShots.IsEmpty()) { Stream->Serialize(HiddenShots.GetData(), int64(HiddenShots.Num()) * sizeof(FHiddenShot)); }
    return Stream->Close() && !Stream->IsError();
}
#endif
