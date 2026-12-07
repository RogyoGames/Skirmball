#include "ArenaHud.h"
#include "../Match/SportCourt.h"
#include "../Match/SportMatch.h"
#include "../Match/ArenaGameMode.h"

#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/Canvas.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

UTexture2D* AArenaHud::LoadArt(const TCHAR* Filename)
{
    UTexture2D* Texture = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("StadiumMedia") / Filename);
    if (!Texture) { UE_LOG(LogTemp, Error, TEXT("Missing stadium texture %s"), Filename); }
    return Texture;
}

void AArenaHud::AddReferencedObjects(UObject* Object, FReferenceCollector& Collector)
{
    static_cast<AArenaHud*>(Object)->Fleet.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Markers.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Stadium.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Lockers.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Audience.Collect(Collector);
    static_cast<AArenaHud*>(Object)->MatchBall.Collect(Collector);
    Super::AddReferencedObjects(Object, Collector);
}

void AArenaHud::BeginPlay()
{
    Super::BeginPlay();
    if (!FApp::CanEverRender()) { return; }
    if (GEngine) { GEngine->SetMaxFPS(120.f); }
#if !UE_BUILD_SHIPPING && !UE_SERVER
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballMotionReview="), MotionReviewPath);
#endif
    Lockers.Load();
    Stadium.Load();
    Audience.Load();
    Fleet.Load();
    Markers.Load();
    Drawing = MakeShared<FChallengerDrawing>();
    Court = LoadArt(TEXT("Court.png"));
    Markings = LoadArt(TEXT("Markings.png"));
    MatchBall.Load();
    Challenger = LoadArt(TEXT("Challenger.png"));
}

void AArenaHud::DrawHUD()
{
    Super::DrawHUD();
    const auto* State = GetWorld()->GetGameState<AMatchState>();
    if (!Canvas || !State) { return; }
    const auto& Frame = State->GetFrame();
    Probe.Sample(Frame.Tick, Frame.Robots.Num(), Frame.Shots.Num(), Canvas->SizeX, Canvas->SizeY);
    Camera.Update(GetGameInstance(),Frame,{double(Canvas->SizeX),double(Canvas->SizeY)},GetWorld()->GetDeltaSeconds());
    const float Scale = Camera.Scale();
    auto Project = [this, Scale](float X, float Y)
    {
        return Camera.Origin()+FVector2D(X,-Y)*Scale;
    };
    auto Sprite = [this, &Project, Scale](UTexture2D* Texture, float X, float Y, float W, float H, FLinearColor Color)
    {
        if (!Texture) { return; }
        const FVector2D P = Project(X - W * .5f, Y + H * .5f);
        DrawTexture(Texture, P.X, P.Y, W * Scale, H * Scale, 0, 0, 1, 1, Color);
    };

    Sprite(Court, 0, 0, 101.33333f, 83.33333f, FLinearColor::White);
    if (Frame.LastScorer >= 0 && Frame.Tick - Frame.LastGoal < 126)
    {
        const float Wave = 1.f - (Frame.Tick - Frame.LastGoal)/126.f;
        Sprite(Markings, 0, 0, 101.33333f, 83.33333f, FLinearColor(1.f,1.f,1.f,Wave));
    }
    Audience.Draw(*Canvas,Frame,Camera.Origin(),Scale,GetWorld()->GetDeltaSeconds());
    if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::F3)) { bDiagnostics = !bDiagnostics; }
    if (bDiagnostics && PlayerOwner)
    {
        const FKey HatchKeys[] = {EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
        for (int I = 0; I < UE_ARRAY_COUNT(HatchKeys); ++I)
        {
            if (PlayerOwner->WasInputKeyJustPressed(HatchKeys[I])) { Stadium.ToggleHatch(I); }
        }
    }
    Stadium.Draw(*this, Frame, Camera.Origin(), Scale, GetWorld()->GetDeltaSeconds());
    Fleet.Draw(*this, Frame, Camera.Origin(), Scale);
    int LocalSlots[Skirmball::FSportMatch::MaxPlayers];
    for (auto& Slot : LocalSlots) { Slot = INDEX_NONE; }
    if (const auto* Instance = GetGameInstance())
    {
        for (const ULocalPlayer* Local : Instance->GetLocalPlayers())
        {
            const auto* Controller = Cast<AMatchController>(Local->PlayerController);
            if (Controller && Controller->GetSeat() >= 0 && Controller->GetSeat() < UE_ARRAY_COUNT(LocalSlots))
            {
                LocalSlots[Controller->GetSeat()] = Local->GetIndexInGameInstance();
            }
        }
    }
    for (int I = 0; I < Frame.Players.Num() && I < UE_ARRAY_COUNT(LocalSlots); ++I)
    {
        const FVector2D P = State->SmoothedPlayer(I);
        const bool bHome = I < Frame.HomeSize;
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
        Channels[27] = 3.f;
        if (Frame.Gestures.IsValidIndex(I))
        {
            const auto& Gesture = Frame.Gestures[I];
            const float Direction = Gesture.Direction * (2.f * PI / 256.f);
            Channels[3] = Gesture.MoveX/127.f; Channels[4] = Gesture.MoveY/127.f;
            Channels[7] = FMath::Cos(Gesture.Sight*.0001f); Channels[8] = FMath::Sin(Gesture.Sight*.0001f);
            Channels[14] = (Pose & 16) != 0; Channels[20] = (Pose & 8) != 0;
            Channels[28] = Gesture.DashAge/255.f;
            Channels[12] = (Gesture.Effects & 1) != 0;
            Channels[16] = Gesture.Kind;
            Channels[17] = Gesture.Kind ? static_cast<uint16>(Frame.Tick - Gesture.LastThrow) / 60.f : 2.f;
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
        if (const auto* Mode=GetWorld()->GetAuthGameMode<AArenaGameMode>())
        {
            Skirmball::FChallengerPose Sample;
            if (Mode->SampleLocalChallenger(I, Sample, Channels[0])) { Sample.Write(Channels); }
        }
        else if (const auto* Instance = GetGameInstance())
        {
            for (const ULocalPlayer* Local : Instance->GetLocalPlayers())
            {
                const auto* Controller = Cast<AMatchController>(Local->PlayerController);
                Skirmball::FChallengerPose Sample;
                if (Controller && Controller->GetSeat()==I && Controller->PredictLocalPose(Sample))
                {
                    Sample.Write(Channels);
                    break;
                }
            }
        }
        Channels[26] = Frame.Status.IsValidIndex(I) && Frame.Status[I] == 0 ? 1.f : 0.f;
        const FVector2D Athlete = Project(Channels[1],Channels[2]);
        if (!(Pose & 4)) { Markers.DrawGround(*this, Athlete, Scale, LocalSlots[I], bHome); }
        if (Drawing && Drawing->Draw(I, Channels, *RigTextures[I], BallSockets[I]))
        {
            const float Width = FChallengerDrawing::Side / FChallengerDrawing::PixelsPerMeter;
            if (!(Pose & 4))
            {
                const auto Corner = Project(Channels[1]-Width*.5f,Channels[2]+Width*.5f);
#if !UE_BUILD_SHIPPING && !UE_SERVER
                if (I == 0 && !MotionReviewPath.IsEmpty() && Frame.Tick >= NextMotionCapture && NextMotionCapture <= 480)
                {
                    CaptureMotion(Frame.Tick, Corner, Width*Scale, I);
                }
#endif
                // The native Skia surface is authored bottom-up for Unity's texture convention.
                DrawTexture(RigTextures[I],Corner.X,Corner.Y,Width*Scale,Width*Scale,0,1,1,-1,FLinearColor::White);
            }
        }
        else if (!(Pose & 4)) { Sprite(Challenger, Channels[1], Channels[2], 1.65f, 1.77f, Color); }
        if ((Pose & 8) && !(Pose & 4)) { Markers.DrawCover(*this, Athlete, Scale, bHome, Channels[0]); }
    }
    for (FIntPoint Shot : Frame.Shots)
    {
        const auto P = Project(Shot.X * .01f, Shot.Y * .01f);
        DrawRect(FLinearColor(1.f,.8f,.3f), P.X - 2, P.Y - 2, 4, 4);
    }
    MatchBall.Draw(*this, Frame, Camera.Origin(), Scale);
    Lockers.Draw(*this, Camera, Frame, RigTextures);
    DrawRect(FLinearColor(.025f,.039f,.044f,1.f),0.f,Canvas->SizeY*.85f,Canvas->SizeX,Canvas->SizeY*.15f);
    DrawText(FString::Printf(TEXT("%d   -   %d"), Frame.Home, Frame.Away), FLinearColor::White,
             Canvas->SizeX * .47f, 12.f, GEngine->GetLargeFont());
    DrawText(TEXT("Skirmball   |   WASD : déplacer     X : passer     F : tirer au but     Espace : dash"),
             FLinearColor::White, 20.f, Canvas->SizeY - 38.f);
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
void AArenaHud::CaptureMotion(uint32 Tick, FVector2D Corner, double Width, int Seat)
{
    float PaintedAt = 0;
    const auto* Pixels = Drawing->UploadedPixels(Seat, PaintedAt);
    if (!Pixels || FScreenshotRequest::IsScreenshotRequested()) { return; }
    const FString Prefix = MotionReviewPath + FString::Printf(TEXT("-%u"), NextMotionCapture);
    const FString View = FString::Printf(TEXT("%u %.6f %.6f %.6f %.6f"), Tick, Corner.X, Corner.Y, Width, PaintedAt);
    if (!FFileHelper::SaveArrayToFile(*Pixels, *(Prefix + TEXT(".rgba"))) ||
        !FFileHelper::SaveStringToFile(View, *(Prefix + TEXT(".view")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to save visual comparison at tick %u"), Tick);
        return;
    }
    FScreenshotRequest::RequestScreenshot(Prefix + TEXT(".png"), false, false);
    NextMotionCapture += 60;
}
#endif
