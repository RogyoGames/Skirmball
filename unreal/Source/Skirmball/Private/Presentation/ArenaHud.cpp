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
    if (OwnsSharedViewport()) { InitializePresentation(); }
}

AArenaHud* AArenaHud::SharedViewport(const APlayerController& Controller)
{
    const auto* Game = Controller.GetGameInstance();
    const auto* Primary = Game ? Game->GetFirstLocalPlayerController(Controller.GetWorld()) : nullptr;
    return Primary ? Cast<AArenaHud>(Primary->GetHUD()) : nullptr;
}

bool AArenaHud::OwnsSharedViewport() const
{
    const auto* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
    return FApp::CanEverRender() && Local && Local->GetIndexInGameInstance() == 0;
}

void AArenaHud::InitializePresentation()
{
#if !UE_BUILD_SHIPPING
    const double Started = FPlatformTime::Seconds();
#endif
    if (GEngine) { GEngine->SetMaxFPS(120.f); }
#if !UE_BUILD_SHIPPING && !UE_SERVER
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballMotionReview="), MotionReviewPath);
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballHealingCapture="), HealingReviewPath);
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
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Skirmball shared viewport initialized seat_index=%d load_ms=%.2f"),
        PlayerOwner->GetLocalPlayer()->GetIndexInGameInstance(), (FPlatformTime::Seconds()-Started)*1000.);
#endif
}

void AArenaHud::DrawHUD()
{
    Super::DrawHUD();
    const auto* State = GetWorld()->GetGameState<AMatchState>();
    if (!Canvas || !State || !OwnsSharedViewport()) { return; }
    // A transferred primary seat can acquire the shared screen after BeginPlay.
    if (!Drawing) { InitializePresentation(); }
    const auto& Frame = State->GetFrame();
    const double FrameStartedAt = FPlatformTime::Seconds();
    FVector2D Positions[8];
    const bool bCourtReady = PrepareChallengers(*State, Positions);
    Probe.Sample(FrameStartedAt, Frame.Tick, Frame.Robots.Num(), Frame.Shots.Num(), Canvas->SizeX, Canvas->SizeY, bCourtReady);
    if (!bCourtReady)
    {
        const bool Failed = Drawing && Drawing->HasFailed();
        DrawText(Failed ? TEXT("Impossible de charger les animations des Challengers.") : TEXT("Préparation du match…"),
                 FLinearColor::White, 30.f, Canvas->SizeY * .48f);
        return;
    }
    Camera.Update(GetGameInstance(),Frame,{double(Canvas->SizeX),double(Canvas->SizeY)},GetWorld()->GetDeltaSeconds());
    const float Scale = Camera.Scale();
    const float MatchSeconds = State->PresentationSeconds();
    const float StatusDiameter = FChallengerMarkers::StatusDiameter(MatchSeconds) * Scale;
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
        const bool bHome = I < Frame.HomeSize;
        const uint8 Pose = Frame.Pose[I];
        const bool Healing = (Frame.Gestures[I].Effects & 16) != 0;
        const FVector2D Athlete = Project(Positions[I].X, Positions[I].Y);
        if (!(Pose & 4)) { Markers.DrawGround(*this, Athlete, Scale, LocalSlots[I], bHome); }
        if (!(Pose & 4))
        {
            const float Width = FChallengerDrawing::Side / FChallengerDrawing::PixelsPerMeter;
            const auto Corner = Project(Positions[I].X - Width*.5f, Positions[I].Y + Width*.5f);
#if !UE_BUILD_SHIPPING && !UE_SERVER
            if (!MotionReviewPath.IsEmpty() && !NextMotionCapture)
            {
                if (GetNetMode() != NM_Client) { NextMotionCapture = 180; }
                else if (Frame.Receipts.Num() >= 2 && Frame.Receipts[0] >= 100 && Frame.Receipts[1] >= 100)
                {
                    NextMotionCapture = ((Frame.Tick / 60) + 2) * 60;
                }
            }
            if (I == 0 && !MotionReviewPath.IsEmpty() && MotionSamples < 6 && NextMotionCapture && Frame.Tick >= NextMotionCapture &&
                Corner.X >= 1 && Corner.Y >= 1 && Corner.X + Width * Scale < Canvas->SizeX && Corner.Y + Width * Scale < Canvas->SizeY * .85f)
            {
                CaptureMotion(Frame.Tick, Corner, Width*Scale, I);
            }
#endif
            DrawTexture(RigTextures[I],Corner.X,Corner.Y,Width*Scale,Width*Scale,0,1,1,-1,FLinearColor::White);
        }
        if (((Pose & 32) || Healing) && !(Pose & 4))
        {
            Markers.DrawStatus(*this, Athlete, StatusDiameter, bHome, Healing);
        }
        if (!(Pose & 4) && Frame.Status.IsValidIndex(I) && Frame.Status[I] && Frame.Gestures.IsValidIndex(I))
        {
            const auto& Gesture = Frame.Gestures[I];
            if (Gesture.Shield || Gesture.Reflector) { DrawDefenceField(I, Gesture, Athlete, Scale, MatchSeconds); }
        }
#if !UE_BUILD_SHIPPING && !UE_SERVER
        if (I == 0 && !HealingReviewPath.IsEmpty() && PlayerOwner && Drawing && !(Pose & 4))
        {
            const auto* Controller = Cast<AMatchController>(PlayerOwner);
            if (Controller && Controller->GetSeat() >= 0)
            {
                CaptureHealing(Frame.Tick, Athlete, StatusDiameter, Healing, Controller->GetSeat());
            }
        }
#endif
    }
    for (FIntPoint Shot : Frame.Shots)
    {
        const auto P = Project(Shot.X * .01f, Shot.Y * .01f);
        DrawRect(FLinearColor(1.f,.8f,.3f), P.X - 2, P.Y - 2, 4, 4);
    }
    MatchBall.Draw(*this, Frame, Camera.Origin(), Scale);
    Lockers.Draw(*this, Camera, Frame, RigTextures);
    const auto* LocalMode = GetWorld()->GetAuthGameMode<AArenaGameMode>();
    if (LocalMode && LocalMode->LocalPhase() == ELocalMatchPhase::Preparation) { return; }
    DrawRect(FLinearColor(.025f,.039f,.044f,1.f),0.f,Canvas->SizeY*.85f,Canvas->SizeX,Canvas->SizeY*.15f);
    DrawText(FString::Printf(TEXT("%d   -   %d"), Frame.Home, Frame.Away), FLinearColor::White,
             Canvas->SizeX * .47f, 12.f, GEngine->GetLargeFont());
    DrawText(TEXT("Skirmball   |   WASD : déplacer     X : passer     F : tirer au but     Espace : dash"),
             FLinearColor::White, 20.f, Canvas->SizeY - 38.f);
}

void AArenaHud::DrawDefenceField(int Seat, const FChallengerGesture& Gesture, FVector2D Center, float Scale, float MatchTime)
{
    constexpr int32 Side = 150;
    constexpr float Density = 48.f;
    if (!FieldDrawing) { FieldDrawing = MakeShared<FChallengerDrawing>(TEXT("ChallengerEffects.txt"), Side, Density); }
    if (!FieldTextures.IsValidIndex(Seat)) { FieldTextures.SetNum(Seat + 1); }
    if (!FieldTextures[Seat])
    {
        FieldTextures[Seat] = UTexture2D::CreateTransient(Side, Side, PF_R8G8B8A8);
        FieldTextures[Seat]->NeverStream = true;
        FieldTextures[Seat]->UpdateResource();
    }
    const float Gaze = Gesture.Sight * .0001f;
    float Channels[32] {};
    Channels[0] = MatchTime;
    Channels[2] = Gesture.Shield > 0;
    Channels[5] = Gesture.Reflector > 0;
    Channels[3] = Channels[6] = Gesture.Deflection / 255.f;
    Channels[4] = Channels[7] = Channels[8] = FMath::Atan2(FMath::Cos(Gaze), FMath::Sin(Gaze));
    FVector2D Socket;
    if (FieldDrawing->Draw(Seat, Channels, *FieldTextures[Seat], Socket))
    {
        const float Width = Side / Density * Scale;
        DrawTexture(FieldTextures[Seat], Center.X - Width*.5f, Center.Y - Width*.5f, Width, Width, 0, 1, 1, -1, FLinearColor::White);
    }
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
void AArenaHud::CaptureHealing(uint32 Tick, FVector2D Center, float Diameter, bool Active, int OwnerSeat)
{
    if (!Tick || FScreenshotRequest::IsScreenshotRequested()) { return; }
    if (Center.X < Diameter || Center.Y < Diameter || Center.X + Diameter >= Canvas->SizeX ||
        Center.Y + Diameter >= Canvas->SizeY * .85f) { return; }

    const TCHAR* Phase = nullptr;
    if (!HasHealingSample || Active != PreviousHealing)
    {
        Phase = Active ? TEXT("on") : HasHealingSample ? TEXT("off") : TEXT("baseline");
    }
    else if (Active && !CapturedSustain && Tick - HealingBegan >= 60) { Phase = TEXT("sustained"); }
    if (!Phase) { return; }
    const FString Prefix = HealingReviewPath + FString::Printf(TEXT("-%u-%s"), Tick, Phase);
    const FString Metadata = FString::Printf(TEXT("%u %d %d %.4f %.4f %.4f"), Tick, OwnerSeat, int(Active), Center.X, Center.Y, Diameter);
    if (!FFileHelper::SaveStringToFile(Metadata, *(Prefix + TEXT(".view")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { return; }
    FScreenshotRequest::RequestScreenshot(Prefix + TEXT(".png"), false, false);
    if (Active && (!HasHealingSample || !PreviousHealing)) { HealingBegan = Tick; CapturedSustain = false; }
    else if (Active) { CapturedSustain = true; }
    HasHealingSample = true;
    PreviousHealing = Active;
}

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
    ++MotionSamples;
    NextMotionCapture = FMath::Max(NextMotionCapture + 60, Tick + 30);
}
#endif
