#include "RescueDrawing.h"
#if !UE_SERVER
#include "ScannerBeam.h"
#endif
#include "TextureResource.h"
#include "../Match/SportMatch.h"
#include "../Network/RemoteMatchHistory.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GameFramework/HUD.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "UObject/GCObject.h"

namespace
{
constexpr float HullWidth = 96.f / 78.f;

void Plate(AHUD& Hud, UTexture2D* Art, FVector2D At, float Width, float Angle, float Opacity = 1.f, float Stretch = 1.f)
{
    if (!Art) { return; }
    const float Height = Width * Art->GetSizeY() / Art->GetSizeX() * Stretch;
    Hud.DrawTexture(Art, At.X - Width * .5f, At.Y - Height * .5f, Width, Height, 0, 0, 1, 1,
        FLinearColor(1,1,1,Opacity), BLEND_Translucent, 1.f, false, Angle, FVector2D(.5,.5));
}
}

void FRescueDrawing::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    const auto Art = [&](const TCHAR* Name) { return FImageUtils::ImportFileAsTexture2D(Root / Name); };
    Hull = Art(TEXT("RescueHull.png"));
    Shadow = Art(TEXT("RescueShadow.png"));
    Reader = Art(TEXT("RescueReader.png"));
    LitReader = Art(TEXT("RescueReaderLit.png"));
    Beam = Art(TEXT("RescueScan.png"));
    Impact = Art(TEXT("RescueImpact.png"));
    AquaStamp = Art(TEXT("RescueKoAqua.png"));
    CoralStamp = Art(TEXT("RescueKoCoral.png"));
}

void FRescueDrawing::Collect(FReferenceCollector& Collector)
{
    Collector.AddReferencedObject(Hull);
    Collector.AddReferencedObject(Shadow);
    Collector.AddReferencedObject(Reader);
    Collector.AddReferencedObject(LitReader);
    Collector.AddReferencedObject(Beam);
    Collector.AddReferencedObject(Impact);
    Collector.AddReferencedObject(AquaStamp);
    Collector.AddReferencedObject(CoralStamp);
}

void FRescueDrawing::DrawShadows(AHUD& Hud, const FMatchView& View, const Skirmball::FSportMatch* Match,
                                 FVector2D Center, float Scale, float Fraction)
{
    Vehicles.Reset();
    for (auto& Scan : Patients) { Scan = {}; }
    const auto& Frame = View.From;
    const float Behind = (1.f - Fraction) * Skirmball::FSportMatch::RuleSeconds;
    for (int I = 0; I < Frame.RobotViews.Num(); ++I)
    {
        const auto& Robot = Frame.RobotViews[I];
        if (Robot.Role != static_cast<uint8>(Skirmball::EFleetRole::Ambulance) || Robot.Passenger >= 8) { continue; }
        FVector2D Ground = View.RobotPosition(I);
        float Heading = View.RobotDegrees(I), Age = View.Age(Robot.StartTick);
        const Skirmball::FAmbulanceMission* LocalMission = nullptr;
        if (Match && I < Match->Fleet().Count())
        {
            const auto& Unit = Match->Fleet().Unit(I);
            if (Unit.Id != Robot.Id || Unit.RescueSlot < 0) { continue; }
            const auto At = Unit.PreviousPosition.InterpolateTo(Unit.Position, Fraction);
            const auto Axis = Unit.PreviousHeading.InterpolateTo(Unit.Heading, Fraction);
            Ground = {At.X, At.Y};
            Heading = FMath::RadiansToDegrees(FMath::Atan2(Axis.Y, Axis.X));
            Age = FMath::Max(0.f, Unit.Age - Behind);
            LocalMission = &Match->Fleet().Rescue(Unit.RescueSlot);
        }
        const float Height = .91f + .33f * FMath::Sin(5.2f * Age + .45f + .27f * FMath::Sin(1.7f * Age));
        const FVector2D Screen = Center + FVector2D(Ground.X, -Ground.Y) * Scale;
        auto& Vehicle = Vehicles.AddDefaulted_GetRef();
        Vehicle.Above = Screen - FVector2D(0, Height * Scale);
        Vehicle.Angle = 90.f - Heading;
        Vehicle.Seat = Robot.Passenger;
        Vehicle.Progress = -1.f;
        Plate(Hud, Shadow, Screen + FVector2D(.10,.12) * Scale, HullWidth * .96f * Scale, Vehicle.Angle);
        if (!Robot.IsScanning()) { continue; }
        auto& Scan = Patients[Vehicle.Seat];
        FVector2D Target;
        if (LocalMission)
        {
            const auto& Patient = Match->Player(Vehicle.Seat);
            const auto Aim = LocalMission->ScanAxis(Patient);
            const auto At = LocalMission->ScanTarget(Patient);
            Scan.Axis = {Aim.X, Aim.Y};
            Target = {At.X, At.Y};
            Scan.Progress = LocalMission->ScanProgress();
        }
        else
        {
            const float Orientation = Robot.ScanBearing * (2.f * PI / FRobotAppearance::ScanBearingUnits);
            Scan.Axis = FVector2D(FMath::Cos(Orientation), FMath::Sin(Orientation));
            Target = FVector2D(Robot.ScanTarget) * .01;
            Scan.Progress = Robot.ScanProgress(View.Tick - Frame.Tick);
        }
        Vehicle.Progress = Scan.Progress;
        Scan.bDelivery = Robot.RescuePhase == static_cast<uint8>(Skirmball::ERescuePhase::Delivery);
        const float T = FMath::SmoothStep(0.f, Scan.bDelivery ? .68f : .70f, Scan.Progress);
        Scan.Front = (Scan.bDelivery ? -1.12f : 1.12f) * (1.f - 2.f * T);
        const auto Front = Target + Scan.Axis * Scan.Front;
        Vehicle.ScanTarget = Center + FVector2D(Front.X, -Front.Y) * Scale;
    }
}

void FRescueDrawing::DrawVehicles(AHUD& Hud, UCanvas& Canvas, float Scale) const
{
    for (const auto& Vehicle : Vehicles)
    {
        const float Progress = Vehicle.Progress;
        const float Extension = FMath::SmoothStep(0.f,.20f,Progress) * (1.f - FMath::SmoothStep(.73f,1.f,Progress));
        const FVector2D Up = FVector2D(0,-1).GetRotated(Vehicle.Angle);
        const FVector2D Lens = Vehicle.Above + Up * (4.5f / 78.f * Extension * Scale);
        Plate(Hud, Hull, Vehicle.Above, HullWidth * Scale, Vehicle.Angle);
        Plate(Hud, Progress >= 0.f ? LitReader : Reader, Lens, HullWidth * Scale, Vehicle.Angle);
        if (Progress <= 0.f || Progress >= 1.f || !Beam || !Beam->GetResource()) { continue; }
        const auto& Scan = Patients[Vehicle.Seat];
        const FVector2D Across(-Scan.Axis.Y * .69f * Scale, -Scan.Axis.X * .69f * Scale);
        const float Glow = FMath::Pow(FMath::Sin(PI * Progress), .45f);
        const float Opacity = FMath::RoundToInt(255.f * Glow) / 255.f;
        const FVector2D Tip = Lens + Up * (31.f / 78.f * Scale);
        const FVector2D Left = Vehicle.ScanTarget - Across, Right = Vehicle.ScanTarget + Across;
#if !UE_SERVER
        if (Skirmball::DrawScannerBeam(Canvas, *Beam, {Tip, Left, Right, Opacity})) { continue; }
#endif
        FCanvasUVTri Tri;
        Tri.V0_Pos = Tip;
        Tri.V1_Pos = Left;
        Tri.V2_Pos = Right;
        Tri.V0_UV = {.5,1};
        Tri.V1_UV = {0,0};
        Tri.V2_UV = {1,0};
        Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = FLinearColor(1,1,1,Opacity);
        FCanvasTriangleItem Fan(Tri, Beam->GetResource());
        Fan.BlendMode = SE_BLEND_Translucent;
        Canvas.DrawItem(Fan);
    }
}

void FRescueDrawing::DrawImpact(AHUD& Hud, const FChallengerGesture& Gesture, float Age, FVector2D Center, float Scale) const
{
    const int Frame = FMath::FloorToInt(Age * 120.f);
    if (!Impact || Frame < 0 || Frame >= 36) { return; }
    const FVector2D At = Center + FVector2D(Gesture.KnockoutAt.X, -Gesture.KnockoutAt.Y) * (.01f * Scale);
    const float Width = 8.f * Scale, Height = Width * Impact->GetSizeY() / Impact->GetSizeX();
    Hud.DrawTexture(Impact, At.X - Width * .5f, At.Y - Height * .5f, Width, Height, (Frame % 6) / 6.f, (Frame / 6) / 6.f,
        1.f / 6.f, 1.f / 6.f, FLinearColor::White, BLEND_Translucent, 1.f, false,
        90.f - Gesture.KnockoutHeading * (360.f / 256.f), FVector2D(.5,.5));
}

void FRescueDrawing::DrawStamp(AHUD& Hud, FVector2D Ground, float Age, float Scale, bool Home) const
{
    if (Age < .035f || Age >= .648f || Scale <= 0.f) { return; }
    const float Settle = FMath::SmoothStep(.035f,.140f,Age);
    const float Dip = FMath::SmoothStep(.460f,.528f,Age);
    const float Rise = FMath::Clamp((Age-.528f)/.120f,0.f,1.f);
    const float Squash = Dip * (1.f - FMath::SmoothStep(0.f,.36f,Rise));
    const float Alpha = FMath::SmoothStep(.035f,.065f,Age) * (1.f - FMath::SmoothStep(.625f,1.f,Rise));
    const float Unit = FMath::Max(.065f, 1.f / Scale);
    const float Width = 41.25f * Unit * (1.f + .40f * (1.f - Settle));
    const float Lift = 1.08f + 2.f * Unit + .18f * Width + Unit * (17.f * Rise * (1.4f - .4f * Rise) - 3.f * Dip);
    const float Stretch = 1.f + .045f * Squash;
    Plate(Hud, Home ? AquaStamp : CoralStamp, Ground - FVector2D(0,Lift * Scale), Width * Scale * Stretch,
        0.f, Alpha, (1.f - .18f * Squash) / Stretch);
}
