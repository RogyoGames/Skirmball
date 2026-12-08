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
#include "HAL/IConsoleManager.h"
#include "Engine/GameViewportClient.h"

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
    static_cast<AArenaHud*>(Object)->Effects.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Sound.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Light.Collect(Collector);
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
#if !UE_BUILD_SHIPPING && !UE_SERVER
    auto& Variables = IConsoleManager::Get();
    const auto* Limit = Variables.FindConsoleVariable(TEXT("t.MaxFPS"));
    const auto* VSync = Variables.FindConsoleVariable(TEXT("r.VSync"));
    UE_LOG(LogTemp, Display, TEXT("Skirmball render settings t.MaxFPS=%.3f r.VSync=%d"),
        Limit ? Limit->GetFloat() : -1.f, VSync ? VSync->GetInt() : -1);
#endif
#if !UE_BUILD_SHIPPING && !UE_SERVER
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballGoalReview="), GoalReviewDirectory);
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballMotionReview="), MotionReviewPath);
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballHealingCapture="), HealingReviewPath);
#endif
    Lockers.Load();
    Stadium.Load();
    Audience.Load();
    Fleet.Load();
    Markers.Load();
    Drawing = MakeShared<FChallengerDrawing>();
    Court = LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/Court.Court"));
    Markings = LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/Markings.Markings"));
    UE_LOG(LogTemp, Display, TEXT("Skirmball court mip levels %d, markings %d"),
        Court ? Court->GetNumMips() : 0, Markings ? Markings->GetNumMips() : 0);
    Minimap = LoadArt(TEXT("Minimap.png"));
    MatchBall.Load();
    Effects.Load();
    Light.Load(*this);
    if (GetNetMode()==NM_Standalone) { Sound.Load(*this); }
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Skirmball shared viewport initialized seat_index=%d load_ms=%.2f"),
        PlayerOwner->GetLocalPlayer()->GetIndexInGameInstance(), (FPlatformTime::Seconds()-Started)*1000.);
#endif
}

void AArenaHud::DrawHUD()
{
    Super::DrawHUD();
    auto* State = GetWorld()->GetGameState<AMatchState>();
    if (!Canvas || !State || !OwnsSharedViewport()) { return; }
    // A transferred primary seat can acquire the shared screen after BeginPlay.
    if (!Drawing) { InitializePresentation(); }
    const double FrameStartedAt = FPlatformTime::Seconds();
    const auto View = State->SampleView(FrameStartedAt);
    const auto& Frame = View.From;
    Camera.Update(GetGameInstance(),View,{double(Canvas->SizeX),double(Canvas->SizeY)},GetWorld()->GetDeltaSeconds());
    FVector2D Positions[8];
    const bool bCourtReady = PrepareChallengers(View, Positions);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    static const bool bPassingDrill = FParse::Param(FCommandLine::Get(), TEXT("SkirmballPassingDrill"));
    static const bool bWaitForSimulatedPlayers = FParse::Param(FCommandLine::Get(), TEXT("SkirmballSimulatedPlayer"));
    const bool bReadyForTrace = (!bPassingDrill && !bWaitForSimulatedPlayers) || (Frame.Receipts.Num() == 8 && !Frame.Receipts.Contains(0u));
    if (bReadyForTrace)
#endif
    {
        Probe.Sample(FrameStartedAt, Frame.Tick, Frame.Robots.Num(), Frame.Shots.Num(), Canvas->SizeX, Canvas->SizeY, bCourtReady, Frame.bFinished);
    }
#if !UE_BUILD_SHIPPING && !UE_SERVER
    if (GetNetMode() == NM_Client && Probe.IsTracing())
    {
        const auto* Observer = Cast<AMatchController>(PlayerOwner);
        const auto VisibleMover = [&](int Seat)
        {
            return Frame.Players.IsValidIndex(Seat) && Observer && Observer->GetSeat() != Seat &&
                !(Frame.Gestures[Seat].Effects & 64) && !(Frame.Pose[Seat] & 4) &&
                Frame.Velocities[Seat].SizeSquared() > 25 * 25 &&
                Camera.Shows(Positions[Seat], false, Seat < Frame.HomeSize ? 0 : 1);
        };
        if (!VisibleMover(TracedRemoteSeat))
        {
            TracedRemoteSeat = INDEX_NONE;
            for (int I = 0; I < Frame.Players.Num(); ++I)
            {
                if (VisibleMover(I)) { TracedRemoteSeat = I; break; }
            }
        }
        const int I = TracedRemoteSeat;
        Probe.RecordObjects(View);
        Probe.RecordRemote(View.Tick, View.MotionTick, State->GetFrame().Tick, I,
                           I >= 0 ? Positions[I] : FVector2D::ZeroVector,
                           I >= 0 ? View.Player(I).Facing : Skirmball::FPoint{}, View.BallPosition(),
                           View.Ball.State.Carrier, View.Ball.State.Flight, View.Ball.State.Charge);
    }
#endif
    if (!bCourtReady)
    {
        const bool Failed = Drawing && Drawing->HasFailed();
        DrawText(Failed ? TEXT("Impossible de charger les animations des Challengers.") : TEXT("Préparation du match…"),
                 FLinearColor::White, 30.f, Canvas->SizeY * .48f);
        return;
    }
    const float Scale = Camera.Scale();
    const auto* LocalMode = GetWorld()->GetAuthGameMode<AArenaGameMode>();
    const auto* Match = LocalMode ? &LocalMode->GetMatch() : nullptr;
    if (Match && GetNetMode()==NM_Standalone) { Sound.Update(*this,*Match,LocalMode->LocalPhase()==ELocalMatchPhase::Playing); }
    const Skirmball::FSportMatch* Standalone = GetNetMode() == NM_Standalone ? Match : nullptr;
    const float Fraction = Standalone ? LocalMode->LocalPresentationFraction() : 1.f;
    const float Behind = (1.f - Fraction) * Skirmball::FSportMatch::RuleSeconds;
    const float MatchSeconds = Standalone ? FMath::Max(0.f, Match->LocalSeconds() - Behind) : float(View.Tick / 60.);
    const float GoalAge = Standalone ? FMath::Max(0.f, Standalone->GoalAge() - Behind) : float((View.Tick - Frame.LastGoal) / 60.);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    if (Standalone && !GoalReviewDirectory.IsEmpty()) { CaptureGoal(*Standalone); }
#endif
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

    Light.SetCues(Audience.AdvanceCues(Frame,GetWorld()->GetDeltaSeconds()));
    if (!Court || !Light.DrawCourt(*Canvas,*Court,Camera.Origin(),Scale))
    {
        Sprite(Court, 0, 0, 101.33333f, 83.33333f, FLinearColor::White);
    }
    if (Frame.LastScorer >= 0 && GoalAge < 2.1f && Markings && !Light.DrawGoal(*Canvas,*Markings,Frame,Camera.Origin(),Scale,GoalAge))
    {
        const float Wave = 1.f - GoalAge / 2.1f;
        Sprite(Markings, 0, 0, 101.33333f, 83.33333f, FLinearColor(1.f,1.f,1.f,Wave));
    }
    Audience.Draw(*Canvas,Light,Camera.Origin(),Scale);
    if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::F3)) { bDiagnostics = !bDiagnostics; }
    if (bDiagnostics && PlayerOwner)
    {
        const FKey HatchKeys[] = {EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
        for (int I = 0; I < UE_ARRAY_COUNT(HatchKeys); ++I)
        {
            if (PlayerOwner->WasInputKeyJustPressed(HatchKeys[I])) { Stadium.ToggleHatch(I); }
        }
    }
    Stadium.Draw(*this, Frame, Camera.Origin(), Scale, GetWorld()->GetDeltaSeconds(), Standalone, GoalAge);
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
        if (!(Frame.Pose[I] & 4)) { Markers.DrawGround(*this, Project(Positions[I].X, Positions[I].Y), Scale, LocalSlots[I], I < Frame.HomeSize); }
    }
    if (Match) { Effects.DrawGround(*this,*Match,Camera.Origin(),Scale,Fraction); }
    else { Effects.DrawGround(*this, View, Camera.Origin(), Scale); }
    Fleet.Draw(*this, View, Match ? &Match->Fleet() : nullptr, Camera.Origin(), Scale, Fraction);
    for (int I = 0; I < Frame.Emitters.Num(); ++I)
    {
        const auto& E = Frame.Emitters[I];
        const bool Mobile = (E.Flags & 1) != 0;
        const int Slot = Mobile ? 2 : 1;
        float Age, Cooldown, Heading;
        FVector2D At;
        if (Match)
        {
            const auto& Unit = Match->Emitter(I);
            const auto Position = Unit.PreviousPosition.InterpolateTo(Unit.Position, Fraction);
            At = {Position.X, Position.Y};
            Age = FMath::Max(0.f, Unit.Age - Behind);
            Cooldown = Unit.Cooldown;
            Heading = FMath::Atan2(Unit.Heading.X, Unit.Heading.Y);
        }
        else
        {
            const auto* Next = View.To.Emitters.FindByPredicate([&](const FEmitterView& Other) {
                return Other.Owner == E.Owner && (Other.Flags & 1) == (E.Flags & 1) && FMath::Abs(int16(Other.Born - E.Born)) <= 1;
            });
            At = FMath::Lerp(FVector2D(E.At), FVector2D(Next ? Next->At : E.At), double(View.Fraction)) * .01;
            Age = FMath::Max(0.f, View.Age(E.Born));
            Cooldown = E.Cooldown / 255.f;
            Heading = PI / 2.f - E.Direction * (2.f * PI / 256.f);
        }
        float Channels[32]{};
        Channels[0] = MatchSeconds;
        Channels[1] = Slot;
        Channels[2] = Mobile ? Age : FMath::Min(.53f, Age);
        Channels[3] = FMath::Clamp((Cooldown - .56f) * 8.f, 0.f, 1.f);
        Channels[4] = Channels[5] = Heading;
        Channels[6] = (E.Flags & 2) != 0;
        DrawCapacity(E.Owner, Slot, Channels, Project(At.X, At.Y), Scale);
    }
    for (int I = 0; I < Frame.Players.Num() && I < UE_ARRAY_COUNT(LocalSlots); ++I)
    {
        const bool bHome = I < Frame.HomeSize;
        const uint8 Pose = Frame.Pose[I];
        const bool Healing = (Frame.Gestures[I].Effects & 16) != 0;
        Drawing->Present(I, *RigTextures[I], BallSockets[I], Painted[I].Remote ? float(View.MotionTick / 60.) : MAX_flt);
#if !UE_BUILD_SHIPPING && !UE_SERVER
        if (Painted[I].Remote && Painted[I].Ready && Painted[I].bVisible && !(Pose & 4))
        {
            Probe.RecordRemoteRig(I, Drawing->CarriesBall(I));
        }
        if (I == (GetNetMode() == NM_Client ? TracedRemoteSeat : 0))
        {
            float UploadedSeconds;
            Drawing->UploadedPixels(I, UploadedSeconds);
            Probe.RecordPose(Painted[I].Time, UploadedSeconds, Drawing->UploadStatus(I), Drawing->LatestCompleted(I));
        }
#endif
        const FVector2D Athlete = Project(Positions[I].X, Positions[I].Y);
        if (Match && !(Pose & 4))
        {
            const auto& Body=Match->Player(I);
            if (!Body.IsDown() && Body.DashSeconds>0)
            {
                const float Travel = Standalone && Body.StartPose.Dashing
                    ? FMath::Lerp(Body.StartPose.DashTravel, Body.DashTravel, Fraction) : Body.DashTravel;
                FCourtEffects::DrawDash(*Canvas, Athlete, {Body.DashDirection.X, -Body.DashDirection.Y}, Travel, Scale);
            }
        }
        if (!Match && (Pose & 1) && !(Pose & 4) && !(Frame.Gestures[I].Effects & 64))
        {
            const float Heading = Frame.Gestures[I].DashHeading * (2.f * PI / 256.f);
            FCourtEffects::DrawDash(*Canvas, Athlete, {FMath::Cos(Heading), -FMath::Sin(Heading)}, View.Player(I).DashTravel, Scale);
        }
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
            if (!Light.DrawActor(*Canvas,I,*RigTextures[I],Corner,Width*Scale,Positions[I],Width))
            {
                DrawTexture(RigTextures[I],Corner.X,Corner.Y,Width*Scale,Width*Scale,0,1,1,-1,FLinearColor::White);
            }
        }
        if (((Pose & 32) || Healing) && !(Pose & 4))
        {
            Markers.DrawStatus(*this, Athlete, StatusDiameter, bHome, Healing);
        }
        if (!(Pose & 4))
        {
            bool Target = false;
            for (int S = 0; S < Frame.Gestures.Num(); ++S) { Target |= LocalSlots[S] != INDEX_NONE && Frame.Gestures[S].Target == I; }
            const auto Carrier = View.Ball.State.Carrier;
            Markers.DrawSelection(*this, Athlete, Scale, MatchSeconds, Target, Frame.Gestures.IsValidIndex(Carrier) && Frame.Gestures[Carrier].Receiver == I);
        }
        if (!(Pose & 4) && Frame.Status.IsValidIndex(I) && Frame.Status[I] && Frame.Gestures.IsValidIndex(I))
        {
            const auto& Gesture = Frame.Gestures[I];
            DrawDefenceField(I, Gesture, Athlete, Scale, MatchSeconds);
        }
        else { Defence[I] = {}; }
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
    if (Match) { Effects.DrawCombat(*this,*Match,Positions,Camera.Origin(),Scale,Fraction); }
    else { Effects.DrawCombat(*this, View, Positions, Camera.Origin(), Scale); }
    MatchBall.Draw(*this, View, Standalone, Camera.Origin(), Scale, Fraction);
    Lockers.Draw(*this, Camera, Frame, RigTextures);
    if (LocalMode && LocalMode->LocalPhase() == ELocalMatchPhase::Preparation) { return; }
    if (Match) { DrawLocalRoster(*Match, LocalSlots, Positions, Fraction); return; }
    DrawRect(FLinearColor(.025f,.039f,.044f,1.f),0.f,Canvas->SizeY*.85f,Canvas->SizeX,Canvas->SizeY*.15f);
    DrawText(FString::Printf(TEXT("%u   -   %u"), Frame.Home, Frame.Away), FLinearColor::White,
             Canvas->SizeX * .47f, 12.f, GEngine->GetLargeFont());
    DrawText(TEXT("Skirmball   |   WASD : déplacer     X : passer     F : tirer au but     Espace : dash"),
             FLinearColor::White, 20.f, Canvas->SizeY - 38.f);
}

void AArenaHud::DrawDefenceField(int Seat, const FChallengerGesture& Gesture, FVector2D Center, float Scale, float MatchTime)
{
    auto& Opening = Defence[Seat];
    if (MatchTime < Opening.Time) { Opening = {}; }
    const float Delta = Opening.Time >= 0.f ? MatchTime - Opening.Time : 0.f;
    Opening.Time = MatchTime;
    constexpr float TravelSeconds = .12f;
    Opening.Shield = FMath::FInterpConstantTo(Opening.Shield, Gesture.Shield ? 1.f : 0.f, Delta, 1.f / TravelSeconds);
    Opening.Reflector = FMath::FInterpConstantTo(Opening.Reflector, Gesture.Reflector ? 1.f : 0.f, Delta, 1.f / TravelSeconds);
    if (Opening.Shield <= 0.f && Opening.Reflector <= 0.f) { return; }
    const float Gaze = Gesture.Sight * .0001f;
    float Channels[32] {};
    Channels[0] = MatchTime;
    Channels[2] = Opening.Shield;
    Channels[5] = Opening.Reflector;
    Channels[3] = Channels[6] = Gesture.Deflection / 255.f;
    Channels[4] = Channels[7] = Channels[8] = FMath::Atan2(FMath::Cos(Gaze), FMath::Sin(Gaze));
    DrawCapacity(Seat, 0, Channels, Center, Scale);
}

void AArenaHud::DrawCapacity(int Seat, int Slot, const float (&Channels)[32], FVector2D Center, float Scale)
{
    constexpr int Sizes[] = {150, 156, 90};
    const int Side = Sizes[Slot];
    constexpr float Density = 48.f;
    auto& DrawingForSlot = FieldDrawings[Slot];
    if (!DrawingForSlot) { DrawingForSlot = MakeShared<FChallengerDrawing>(TEXT("ChallengerEffects.txt"), Side, Density); }
    const int Index = Slot * Skirmball::FSportMatch::MaxPlayers + Seat;
    if (!FieldTextures.IsValidIndex(Index)) { FieldTextures.SetNum(Index+1); }
    auto& Texture = FieldTextures[Index];
    if (!Texture)
    {
        Texture = UTexture2D::CreateTransient(Side, Side, PF_R8G8B8A8);
        Texture->NeverStream = true;
        Texture->UpdateResource();
    }
    FVector2D Socket;
    if (DrawingForSlot->Draw(Seat, Channels, *Texture, Socket))
    {
        const float Width = Side / Density * Scale;
        DrawTexture(Texture, Center.X - Width*.5f, Center.Y - Width*.5f, Width, Width, 0, 1, 1, -1, FLinearColor::White);
    }
}

#if !UE_BUILD_SHIPPING && !UE_SERVER
void AArenaHud::CaptureGoal(const Skirmball::FSportMatch& Match)
{
    if (GoalReviewStage >= 2 || Match.Scorer() < 0 || FScreenshotRequest::IsScreenshotRequested()) { return; }
    const float Age = Match.GoalAge();
    const float Start = GoalReviewStage == 0 ? .14f : 2.45f;
    const float End = GoalReviewStage == 0 ? .26f : 2.58f;
    if (Age < Start || Age >= End) { return; }
    const FString Name = GoalReviewDirectory / (GoalReviewStage == 0 ? TEXT("net") : TEXT("kickoff"));
    const FString Metadata = FString::Printf(TEXT("time=%.6f age=%.6f impact_y=%.6f score=%d-%d\n"),
        Match.ElapsedSeconds(), Age, Match.GoalHeightOnCourt(), Match.Score(0), Match.Score(1));
    if (FFileHelper::SaveStringToFile(Metadata, *(Name + TEXT(".view")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        FScreenshotRequest::RequestScreenshot(Name + TEXT(".png"), false, false);
        ++GoalReviewStage;
    }
}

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
