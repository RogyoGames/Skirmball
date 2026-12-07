#include "ArenaHud.h"
#include "../Match/SportCourt.h"
#include "../Match/SportMatch.h"

#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

UTexture2D* AArenaHud::LoadArt(const TCHAR* Filename)
{
    UTexture2D* Texture = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("StadiumMedia") / Filename);
    if (!Texture) { UE_LOG(LogTemp, Error, TEXT("Missing stadium texture %s"), Filename); }
    return Texture;
}

void AArenaHud::AddReferencedObjects(UObject* Object, FReferenceCollector& Collector)
{
    static_cast<AArenaHud*>(Object)->Fleet.Collect(Collector);
    Super::AddReferencedObjects(Object, Collector);
}

void AArenaHud::BeginPlay()
{
    Super::BeginPlay();
    if (!FApp::CanEverRender()) { return; }
    if (GEngine) { GEngine->SetMaxFPS(120.f); }
    Fleet.Load();
    Drawing = MakeShared<FChallengerDrawing>();
    Court = LoadArt(TEXT("Court.png"));
    Markings = LoadArt(TEXT("Markings.png"));
    Ball = LoadArt(TEXT("Ball.png"));
    Hatch = LoadArt(TEXT("EquipmentLift.png"));
    Challenger = LoadArt(TEXT("Challenger.png"));
}

void AArenaHud::DrawHUD()
{
    Super::DrawHUD();
    const auto* State = GetWorld()->GetGameState<AMatchState>();
    if (!Canvas || !State) { return; }
    const auto& Frame = State->GetFrame();
    Probe.Sample(Frame.Tick, Frame.Robots.Num(), Frame.Shots.Num(), Canvas->SizeX, Canvas->SizeY);
    const float Scale = FMath::Min(Canvas->SizeX / 81.f, Canvas->SizeY / 51.f);
    auto Project = [this, Scale](float X, float Y)
    {
        return FVector2D(Canvas->SizeX * .5f + X * Scale, Canvas->SizeY * .5f - Y * Scale);
    };
    auto Sprite = [this, &Project, Scale](UTexture2D* Texture, float X, float Y, float W, float H, FLinearColor Color)
    {
        if (!Texture) { return; }
        const FVector2D P = Project(X - W * .5f, Y + H * .5f);
        DrawTexture(Texture, P.X, P.Y, W * Scale, H * Scale, 0, 0, 1, 1, Color);
    };

    Sprite(Court, 0, 0, 101.33333f, 83.33333f, FLinearColor::White);
    Sprite(Markings, 0, 0, 101.33333f, 83.33333f, FLinearColor::White);
    for (int I = 0; Hatch && I < 4; ++I)
    {
        auto Position = Skirmball::FSportCourt::Hatch(I);
        const auto Corner = Project(Position.X - 2.f, Position.Y + 2.f);
        DrawTexture(Hatch, Corner.X, Corner.Y, 4.f * Scale, 4.f * Scale, 0, 0, .125f, .5f);
    }
    Fleet.Draw(*this, Frame, FVector2D(Canvas->SizeX, Canvas->SizeY) * .5, Scale);
    for (int I = 0; I < Frame.Players.Num(); ++I)
    {
        const auto* OwnerController = Cast<AMatchController>(PlayerOwner);
        const FVector2D P = OwnerController && OwnerController->GetSeat() == I ?
            OwnerController->PredictedPosition(Frame) : State->SmoothedPlayer(I);
        const bool bHome = I < Frame.Players.Num() / 2;
        const FLinearColor Color = bHome ? FLinearColor(.35f, 1.f, .94f) : FLinearColor(1.f, .45f, .37f);
        while (RigTextures.Num() <= I)
        {
            auto* Texture = UTexture2D::CreateTransient(FChallengerDrawing::Side, FChallengerDrawing::Side, PF_R8G8B8A8);
            Texture->NeverStream = true;
            Texture->UpdateResource();
            RigTextures.Add(Texture);
        }
        float Channels[32] {};
        const float Angle = Frame.Heading.IsValidIndex(I) ? Frame.Heading[I] * .0001f : 0.f;
        const uint8 Pose = Frame.Pose.IsValidIndex(I) ? Frame.Pose[I] : 0;
        Channels[0] = GetWorld()->GetTimeSeconds();
        Channels[1] = P.X * .01f;
        Channels[2] = P.Y * .01f;
        Channels[5] = Channels[7] = FMath::Cos(Angle);
        Channels[6] = Channels[8] = FMath::Sin(Angle);
        if (Pose & 2) { Channels[3] = Channels[5]; Channels[4] = Channels[6]; }
        Channels[9] = Frame.Equipment.IsValidIndex(I) ? Frame.Equipment[I] : 0;
        Channels[10] = bHome ? 0.f : 1.f;
        Channels[11] = (Pose & 1) ? 1.f : 0.f;
        Channels[15] = Frame.Carrier == I ? 1.f : 0.f;
        if (Frame.Velocities.IsValidIndex(I))
        {
            const FVector2D Movement = FVector2D(Frame.Velocities[I]).GetClampedToMaxSize(610) / 610.;
            Channels[3] = Movement.X; Channels[4] = Movement.Y;
        }
        Channels[27] = 3.f;
        if (Frame.Gestures.IsValidIndex(I))
        {
            const auto& Gesture = Frame.Gestures[I];
            const float Direction = Gesture.Direction * (2.f * PI / 256.f);
            Channels[12] = (Gesture.Effects & 1) != 0;
            Channels[16] = Gesture.Kind;
            Channels[17] = static_cast<uint16>(Frame.Tick - Gesture.LastThrow) / 60.f;
            Channels[18] = FMath::Cos(Direction); Channels[19] = FMath::Sin(Direction);
            Channels[22] = Gesture.Power / 255.f;
            Channels[24] = (Gesture.Effects & 4) != 0;
            Channels[25] = (Gesture.Effects & 2) != 0;
            if (Gesture.Effects & 8) { Channels[27] = static_cast<uint16>(Frame.Tick - Gesture.LastShot) / 60.f; }
            if (Frame.Carrier == I && Frame.BallCharge == Skirmball::Shot)
            {
                const float Power = Frame.ChargePower / 255.f;
                const float Windup = FMath::SmoothStep(0.f, 1.f, Power * (.65f / .48f));
                Channels[16] = 3; Channels[17] = FMath::Lerp(-.76f, -.13f, Windup) * (.52f + .48f * Power);
                Channels[22] = Power;
            }
        }
        Channels[26] = Frame.Status.IsValidIndex(I) && Frame.Status[I] == 0 ? 1.f : 0.f;
        if (Drawing && Drawing->Draw(I, Channels, *RigTextures[I], BallSockets[I]))
        {
            const float Width = FChallengerDrawing::Side / FChallengerDrawing::PixelsPerMeter;
            Sprite(RigTextures[I], Channels[1], Channels[2], Width, Width, FLinearColor::White);
        }
        else { Sprite(Challenger, Channels[1], Channels[2], 1.65f, 1.77f, Color); }
    }
    for (FIntPoint Shot : Frame.Shots)
    {
        const auto P = Project(Shot.X * .01f, Shot.Y * .01f);
        DrawRect(FLinearColor(1.f,.8f,.3f), P.X - 2, P.Y - 2, 4, 4);
    }
    const FVector2D Offset = Frame.Carrier >= 0 && Frame.Carrier < 8 ? BallSockets[Frame.Carrier] : FVector2D::ZeroVector;
    Sprite(Ball, Frame.Ball.X * .01f + Offset.X, Frame.Ball.Y * .01f + Offset.Y, 1.1f, .825f, FLinearColor::White);
    DrawText(FString::Printf(TEXT("%d   -   %d"), Frame.Home, Frame.Away), FLinearColor::White,
             Canvas->SizeX * .47f, 12.f, GEngine->GetLargeFont());
    DrawText(TEXT("Skirmball   |   WASD : déplacer     X : passer     F : tirer au but     Espace : dash"),
             FLinearColor::White, 20.f, Canvas->SizeY - 38.f);
}
