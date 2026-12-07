#include "FleetDrawing.h"
#include "../Network/MatchState.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "UObject/GCObject.h"

namespace
{
struct FFleetFrame { float U, V, UW, VH, Width, Height, OffsetX, OffsetY, Yaw; };
struct FFleetClip { const TCHAR* File; int First, Count; float Duration; bool bLoop; };
#include "FleetFrames.inl"
}

void FFleetDrawing::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    for (const auto& Clip : Clips)
    {
        Sheets.Add(FImageUtils::ImportFileAsTexture2D(Root / Clip.File));
    }
    Medic = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Medic.png"));
}

UTexture2D* FFleetDrawing::Portrait(int Role, FBox2f& UV, FVector2D& Size) const
{
    if (Role == 8)
    {
        UV = FBox2f({0,0},{1,1});
        if (Medic) { Size = FVector2D(Medic->GetSizeX(), Medic->GetSizeY()); }
        return Medic;
    }
    if (Role < 0 || Role >= UE_ARRAY_COUNT(RolePoses)) { return nullptr; }
    const int Clip = RolePoses[Role][0];
    if (!Sheets.IsValidIndex(Clip) || !Sheets[Clip]) { return nullptr; }
    const auto& Cell = Frames[Clips[Clip].First];
    UV = FBox2f({Cell.U,Cell.V},{Cell.U + Cell.UW,Cell.V + Cell.VH});
    Size = FVector2D(Cell.UW * Sheets[Clip]->GetSizeX(), Cell.VH * Sheets[Clip]->GetSizeY());
    return Sheets[Clip];
}

void FFleetDrawing::Collect(FReferenceCollector& Collector)
{
    Collector.AddReferencedObjects(Sheets);
    Collector.AddReferencedObject(Medic);
}

void FFleetDrawing::Draw(AHUD& Hud, const FMatchFrame& Frame, FVector2D Center, float Scale) const
{
    for (int I = 0; I < Frame.Robots.Num() && Frame.RobotViews.IsValidIndex(I); ++I)
    {
        const auto& View = Frame.RobotViews[I];
        const float Yaw = 90.f - View.Direction * (360.f / 256.f);
        const FVector2D At = Center + FVector2D(Frame.Robots[I].X, -Frame.Robots[I].Y) * (.01f * Scale);
        if (View.Role == 8)
        {
            if (Medic)
            {
                const float Size = 2.35f * Scale;
                Hud.DrawTexture(Medic, At.X-Size*.5f, At.Y-Size*.5f, Size, Size, 0, 0, 1, 1,
                    FLinearColor::White, BLEND_Translucent, 1.f, false, Yaw, FVector2D(.5,.5));
            }
            continue;
        }
        if (View.Role >= UE_ARRAY_COUNT(RolePoses) || View.Pose >= 5) { continue; }
        const int ClipId = RolePoses[View.Role][View.Pose];
        if (!Sheets.IsValidIndex(ClipId) || !Sheets[ClipId]) { continue; }
        const auto& Clip = Clips[ClipId];
        const float Phase = static_cast<uint16>(Frame.Tick - View.StartTick) / (60.f * Clip.Duration);
        const int Index = FMath::Min(Clip.Count-1, FMath::FloorToInt((Clip.bLoop ? FMath::Frac(Phase) : FMath::Min(1.f,Phase))*Clip.Count));
        const auto& Region = Frames[Clip.First + Index];
        const FVector2D Offset = FVector2D(Region.OffsetX, -Region.OffsetY).GetRotated(Yaw) * Scale;
        const FVector2D TopLeft = At + Offset - FVector2D(Region.Width, Region.Height) * (.5f * Scale);
        Hud.DrawTexture(Sheets[ClipId], TopLeft.X, TopLeft.Y, Region.Width*Scale, Region.Height*Scale,
            Region.U, Region.V, Region.UW, Region.VH, FLinearColor::White, BLEND_Translucent, 1.f, false,
            Yaw - Region.Yaw, FVector2D(.5,.5));
    }
}
