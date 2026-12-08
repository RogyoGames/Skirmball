#include "FleetDrawing.h"
#include "../Match/SportMatch.h"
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

struct FClipSample
{
    int Index;
    float Seconds;
};

FClipSample LocalClip(const Skirmball::FAutomaton& Unit, float Behind)
{
    using Skirmball::EFleetRole;
    const auto Role = static_cast<uint8>(Unit.Role);
    const float Age = FMath::Max(0.f, Unit.Age - Behind);
    const auto Duration = [](EFleetClip Clip) { return Clips[static_cast<int>(Clip)].Duration; };
    if (Unit.Role == EFleetRole::Carrier)
    {
        constexpr float DropSeconds = 3.f;
        const float DeployAt = DropSeconds - Duration(EFleetClip::PorteurDeploy);
        const float LandAt = DeployAt - Duration(EFleetClip::PorteurLand);
        if (Age >= DropSeconds && Unit.bReturning) { return {int(EFleetClip::PorteurEmpty), Age - DropSeconds}; }
        if (Age >= DeployAt) { return {int(EFleetClip::PorteurDeploy), Age - DeployAt}; }
        if (Age >= LandAt) { return {int(EFleetClip::PorteurLand), Age - LandAt}; }
        return {int(EFleetClip::PorteurMove), Age * Duration(EFleetClip::PorteurMove) / LandAt};
    }
    if (Unit.Role == EFleetRole::Barricade)
    {
        constexpr float GuardAt = 4.f;
        const float DeployAt = GuardAt - Duration(EFleetClip::BarricadeDeploy);
        if (Age >= GuardAt) { return {int(EFleetClip::BarricadeGuard), Age - GuardAt}; }
        if (Age >= DeployAt) { return {int(EFleetClip::BarricadeDeploy), Age - DeployAt}; }
    }
    else if (Unit.Role != EFleetRole::Cleaner)
    {
        const int Attack = Unit.Role == EFleetRole::Heavy && Unit.AttackCount % 2 == 0
            ? int(EFleetClip::LourdAlternate) : RolePoses[Role][1];
        const float AttackAge = FMath::Max(0.f, Unit.ActionAge - Behind);
        if (AttackAge < Clips[Attack].Duration) { return {Attack, AttackAge}; }
    }
    return {RolePoses[Role][0], Age};
}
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

void FFleetDrawing::Draw(AHUD& Hud, const FMatchView& MatchView, const Skirmball::FStadiumFleet* LocalFleet, FVector2D Center, float Scale, float Fraction) const
{
    const auto& Frame = MatchView.From;
    for (int I = 0; I < Frame.Robots.Num() && Frame.RobotViews.IsValidIndex(I); ++I)
    {
        const auto& View = Frame.RobotViews[I];
        const auto* Local = LocalFleet && I < LocalFleet->Count() ? &LocalFleet->Unit(I) : nullptr;
        const auto Direction = Local ? Local->PreviousHeading.InterpolateTo(Local->Heading, Fraction) : Skirmball::FPoint{};
        const auto Position = Local ? Local->PreviousPosition.InterpolateTo(Local->Position, Fraction) : Skirmball::FPoint{};
        const float Heading = Local ? FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)) : MatchView.RobotDegrees(I);
        const float Yaw = 90.f - Heading;
        const auto Ground = Local ? FVector2D(Position.X, Position.Y) : MatchView.RobotPosition(I);
        const FVector2D WorldPosition(Ground.X, -Ground.Y);
        const FVector2D At = Center + WorldPosition * Scale;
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
        if (View.Role >= UE_ARRAY_COUNT(RolePoses)) { continue; }
        Skirmball::FAutomaton Remote;
        if (!Local)
        {
            Remote.Role = static_cast<Skirmball::EFleetRole>(View.Role);
            Remote.Age = (uint16(Frame.Tick - View.StartTick) + float(MatchView.Tick - Frame.Tick)) / 60.f;
            Remote.ActionAge = (uint16(Frame.Tick - View.ActionTick) + float(MatchView.Tick - Frame.Tick)) / 60.f;
            Remote.bReturning = (View.Pose & 1) != 0;
            Remote.AttackCount = (View.Pose >> 1) & 1;
        }
        const auto Sample = LocalClip(Local ? *Local : Remote, Local ? (1.f - Fraction) * Skirmball::FSportMatch::RuleSeconds : 0.f);
        const int ClipId = Sample.Index;
        if (!Sheets.IsValidIndex(ClipId) || !Sheets[ClipId]) { continue; }
        const auto& Clip = Clips[ClipId];
        const float Phase = Sample.Seconds / Clip.Duration;
        const int Index = FMath::Min(Clip.Count-1, FMath::FloorToInt((Clip.bLoop ? FMath::Frac(Phase) : FMath::Min(1.f,Phase))*Clip.Count));
        const auto& Region = Frames[Clip.First + Index];
        const FVector2D Offset = FVector2D(Region.OffsetX, -Region.OffsetY).GetRotated(Yaw) * Scale;
        const FVector2D TopLeft = At + Offset - FVector2D(Region.Width, Region.Height) * (.5f * Scale);
        Hud.DrawTexture(Sheets[ClipId], TopLeft.X, TopLeft.Y, Region.Width*Scale, Region.Height*Scale,
            Region.U, Region.V, Region.UW, Region.VH, FLinearColor::White, BLEND_Translucent, 1.f, false,
            Yaw - Region.Yaw, FVector2D(.5,.5));
    }
}
