#include "ArenaHud.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "EmitterPresentation.h"
#include "../Match/SportCourt.h"
#include "../Match/SportMatch.h"
#include "../Match/ArenaGameMode.h"

#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/Canvas.h"
#include "CanvasTypes.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "HAL/IConsoleManager.h"

UTexture2D* AArenaHud::LoadArt(const TCHAR* Filename)
{
    UTexture2D* Texture = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("StadiumMedia") / Filename);
    if (!Texture) { UE_LOG(LogTemp, Error, TEXT("Missing stadium texture %s"), Filename); }
    return Texture;
}

void AArenaHud::AddReferencedObjects(UObject* Object, FReferenceCollector& Collector)
{
    static_cast<AArenaHud*>(Object)->Fleet.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Rescue.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Markers.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Assists.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Stadium.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Lockers.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Audience.Collect(Collector);
    static_cast<AArenaHud*>(Object)->MatchBall.Collect(Collector);
    static_cast<AArenaHud*>(Object)->Effects.Collect(Collector);
    static_cast<AArenaHud*>(Object)->CombatField.Collect(Collector);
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
#if !UE_SERVER
    if (auto* Viewport = GetWorld()->GetGameViewport())
    {
        // The sport draws its lighting, including goals and spotlights, on the shared Canvas.
        const bool bGameViewport = GetWorld()->WorldType == EWorldType::Game;
        bool bCanvasScene = bGameViewport;
        bool bUnlitBackground = bGameViewport;
#if !UE_BUILD_SHIPPING
        bUnlitBackground = (bUnlitBackground || FParse::Param(FCommandLine::Get(), TEXT("SkirmballUnlitWorld"))) &&
            !FParse::Param(FCommandLine::Get(), TEXT("SkirmballLitWorld"));
        Viewport->bDisableWorldRendering = FParse::Param(FCommandLine::Get(), TEXT("SkirmballSkipWorldScene"));
        bCanvasScene = (bCanvasScene || FParse::Param(FCommandLine::Get(), TEXT("SkirmballCanvasScene"))) &&
            !FParse::Param(FCommandLine::Get(), TEXT("SkirmballWorldScene"));
#endif
        // Keep the viewport and Canvas submission cycle. Only the empty 3D scene pass is redundant.
        if (bCanvasScene) { Viewport->EngineShowFlags.SetRendering(false); }
        if (bUnlitBackground)
        {
            Viewport->EngineShowFlags.DisableFeaturesForUnlit();
        }
#if !UE_BUILD_SHIPPING
        UE_LOG(LogTemp, Display, TEXT("Skirmball background lighting=%d postprocess=%d"),
            int(Viewport->EngineShowFlags.Lighting), int(Viewport->EngineShowFlags.PostProcessing));
        UE_LOG(LogTemp, Display, TEXT("Skirmball viewport world_scene=%d scene_pass=%d"),
            int(!Viewport->bDisableWorldRendering), int(Viewport->EngineShowFlags.Rendering));
#endif
    }
#endif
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
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballLockerScreens="), LockerReviewPath);
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballOrdnanceScreens="), OrdnanceReviewPath);
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballMotionReview="), MotionReviewPath);
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballHealingCapture="), HealingReviewPath);
#endif
    Lockers.Load();
    Stadium.Load();
    Audience.Load();
    CombatField.Load();
    Fleet.Load(CombatField);
    Rescue.Load();
    Markers.Load();
    Assists.Load();
    Drawing = MakeShared<FChallengerDrawing>();
    Court = LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/Court.Court"));
    Markings = LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/Markings.Markings"));
    UE_LOG(LogTemp, Display, TEXT("Skirmball court mip levels %d, markings %d"),
        Court ? Court->GetNumMips() : 0, Markings ? Markings->GetNumMips() : 0);
    Minimap = LoadArt(TEXT("Minimap.png"));
    CapacityIcons = LoadArt(TEXT("CapacityIcons.png"));
    MatchBall.Load();
    Effects.Load(CombatField);
    Light.Load(*this);
    Sound.Load(*this);
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Skirmball shared viewport initialized seat_index=%d load_ms=%.2f"),
        PlayerOwner->GetLocalPlayer()->GetIndexInGameInstance(), (FPlatformTime::Seconds()-Started)*1000.);
#endif
}

void AArenaHud::DrawHUD()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_DrawArenaViewport);
    Super::DrawHUD();
    auto* State = GetWorld()->GetGameState<AMatchState>();
    if (!Canvas || !State || !OwnsSharedViewport()) { return; }
    // A transferred primary seat can acquire the shared screen after BeginPlay.
    if (!Drawing) { InitializePresentation(); }
#if !UE_SERVER
    // Loading and preparation can leave part of the back buffer uncovered.
    auto* Viewport = GetWorld()->GetGameViewport();
    if (Canvas->Canvas && Viewport && !Viewport->EngineShowFlags.Rendering)
    {
        Canvas->Canvas->Clear(FLinearColor::Black);
    }
#endif
    const double FrameStartedAt = FPlatformTime::Seconds();
    const auto View = State->SampleView(FrameStartedAt);
    const auto& Frame = View.From;
    Camera.Update(GetGameInstance(),View,{double(Canvas->SizeX),double(Canvas->SizeY)},GetWorld()->GetDeltaSeconds());
    FVector2D Positions[8];
    uint8 DashMask = 0;
    bCourtReady = PrepareChallengers(View, Positions, DashMask);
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
        Probe.RecordObjects(View, Camera);
        Probe.RecordRemote(View.Tick, View.MotionTick, View.GaitHorizonTicks, State->GetFrame().Tick, I,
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
    auto* LocalMode = GetWorld()->GetAuthGameMode<AArenaGameMode>();
    const auto* Match = LocalMode ? &LocalMode->GetMatch() : nullptr;
    Sound.Update(*this, Frame, View.Ball.State.Carrier, DashMask,
          LocalMode ? LocalMode->LocalPhase() == ELocalMatchPhase::Playing : !Frame.ShowsResultAt(View.Tick));
    const Skirmball::FSportMatch* Standalone = GetNetMode() == NM_Standalone ? Match : nullptr;
    const float Fraction = Standalone ? LocalMode->LocalPresentationFraction() : 1.f;
    const float Behind = (1.f - Fraction) * Skirmball::FSportMatch::RuleSeconds;
    const float MatchSeconds = Standalone ? FMath::Max(0.f, Match->LocalSeconds() - Behind) : float(View.Tick / 60.);
    const float GoalAge = Standalone ? FMath::Max(0.f, Standalone->GoalAge() - Behind) : float((View.Tick - Frame.LastGoal) / 60.);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    if (Standalone)
    {
        if (!GoalReviewDirectory.IsEmpty()) { CaptureGoal(*Standalone); }
        LocalMode->CapturePresentationReviews(Camera.Origin(), Scale);
    }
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

    DrawRect(FLinearColor(FColor(10, 19, 22)), 0, 0, Canvas->SizeX, Canvas->SizeY * .85);
    float LightStep = 0.f;
    const float* Cues = Audience.AdvanceCues(Frame, View.BallPosition(), GetWorld()->GetDeltaSeconds(), LightStep);
    Light.SetCues(Cues, View, Standalone, MatchSeconds, MakeArrayView(Positions, Frame.Players.Num()), LightStep, GoalAge);
    if (!Court || !Light.DrawCourt(*Canvas,*Court,Camera.Origin(),Scale))
    {
        Sprite(Court, 0, 0, Skirmball::FSportCourt::Width(), Skirmball::FSportCourt::Height(), FLinearColor::White);
    }
    Audience.Draw(*Canvas, Light, Camera.Origin(), Scale);
    Lockers.DrawOnPitch(*this, Camera, Frame, CapacityIcons);
    if (Light.ShowsGoalCircuits(Frame, GoalAge) && Markings && !Light.DrawGoal(*Canvas,*Markings,Frame,Camera.Origin(),Scale,GoalAge))
    {
        const float Wave = 1.f - GoalAge / 2.1f;
        Sprite(Markings, 0, 0, Skirmball::FSportCourt::Width(), Skirmball::FSportCourt::Height(), FLinearColor(1.f,1.f,1.f,Wave));
    }
    if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::F3)) { bDiagnostics = !bDiagnostics; }
    const float StockAge = Standalone ? FMath::Max(0.f, Standalone->OfferAge() - Behind) : View.Age(Frame.StockChangedTick);
    const float FinishAge = Frame.bFinished ? FMath::Max(0.f, MatchSeconds - Frame.FinishedAtTick / 60.f) : 0.f;
    Stadium.Draw(*Canvas, Frame, Camera.Origin(), Scale, GetWorld()->GetDeltaSeconds(), Standalone, GoalAge, StockAge, FinishAge, Light);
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
    float Recovery[Skirmball::FSportMatch::MaxPlayers]{};
    for (const auto& Cue : Frame.Cues)
    {
        if (Cue.Kind != FCourtCue::Recovery || Cue.Value >= UE_ARRAY_COUNT(Recovery)) { continue; }
        const float Age = Standalone ? MatchSeconds - Standalone->Player(Cue.Value).LastRecoveryTime : View.Age(Cue.Born);
        const float Strength = FMath::Clamp(1.f - Age/.32f, 0.f, 1.f);
        Recovery[Cue.Value] = Strength;
        Markers.DrawRecovery(*this, Project(Cue.At.X*.01f,Cue.At.Y*.01f), Scale, Strength);
    }
    TArray<FChallengerGroundMarker, TInlineAllocator<Skirmball::FSportMatch::MaxPlayers>> GroundMarkers;
    for (int I = 0; I < Frame.Players.Num() && I < UE_ARRAY_COUNT(LocalSlots); ++I)
    {
        if (!(Frame.Pose[I] & 4) && Frame.Status[I])
        {
            GroundMarkers.Add({Project(Positions[I].X, Positions[I].Y), LocalSlots[I], I < Frame.HomeSize, Recovery[I]});
        }
    }
    Markers.DrawGround(*Canvas, Scale, GroundMarkers);
    for (int I = 0; I < Frame.Players.Num() && I < UE_ARRAY_COUNT(LocalSlots); ++I)
    {
        if (Painted[I].JumpHeight > 0.f && !(Frame.Pose[I] & 4))
        {
            Effects.DrawFlightShadow(*this, Project(Positions[I].X, Positions[I].Y), 1.7f * Scale);
        }
    }
    const auto Field = CombatField.Project(*Canvas, Camera.Origin(), Scale);
    if (Match) { Effects.DrawGround(*this, Field, *Match, Camera.Origin(), Scale, Fraction); }
    else { Effects.DrawGround(*this, Field, View, Camera.Origin(), Scale); }
    Assists.Update(View, LocalSlots, Positions, Match ? &Match->Fleet() : nullptr, Fraction, MatchSeconds);
    Assists.Draw(*Canvas, Camera.Origin(), Scale, false);
    Fleet.DrawOrdnance(*this, Field, View, Match, Camera.Origin(), Scale, Fraction, EOrdnanceLayer::Shadow);
    TArray<FEmitterPresentation, TInlineAllocator<16>> Emitters;
    uint8 GroundedOwners[2] {};
    const int EmitterCount = Match ? Match->NumEmitters() : Frame.Emitters.Num();
    for (int I = 0; I < EmitterCount; ++I)
    {
        const auto E = Match ? FEmitterPresentation::Sample(Match->Emitter(I), Fraction) : FEmitterPresentation::Sample(View, I);
        if (!E.bReleased || E.Owner < 0 || E.Owner >= Skirmball::FSportMatch::MaxPlayers) { continue; }
        Emitters.Add(E);
        if (E.InFlight()) { Effects.DrawFlightShadow(*this, Project(E.Ground.X, E.Ground.Y), Scale); }
        else { GroundedOwners[E.bMobile ? 1 : 0] |= uint8(1u << E.Owner); }
    }
    Rescue.DrawShadows(*this, View, Match, Camera.Origin(), Scale, Fraction);
    MatchBall.Sample(View, Standalone, Camera.Origin(), Scale, Fraction);
    MatchBall.DrawShadow(*this);
    Fleet.Draw(*this, View, Match ? &Match->Fleet() : nullptr, Camera.Origin(), Scale, Fraction);
    // Deployed mechanisms share a layer. An earlier emplacement covers a later arrival at the same spot.
    for (int I = Emitters.Num() - 1; I >= 0; --I)
    {
        const auto& E = Emitters[I];
        const int Slot = E.bMobile ? 2 : 1;
        const uint8 OwnerBit = uint8(1u << E.Owner);
        // Keep the existing emplacement on its own surface until the replacement lands.
        if (E.InFlight() && (GroundedOwners[Slot - 1] & OwnerBit)) { continue; }
        float Channels[32]{};
        Channels[0] = MatchSeconds;
        Channels[1] = Slot;
        Channels[2] = E.bMobile ? E.Age : FMath::Min(.53f, E.Settling);
        Channels[3] = FMath::Clamp((E.Cooldown - .56f) * 8.f, 0.f, 1.f);
        Channels[4] = Channels[5] = E.Heading;
        Channels[6] = E.bOffensive;
        // A released device prepares its ground artwork during flight. Its world layer starts at touchdown.
        UTexture2D* Texture = UpdateCapacity(E.Owner, Slot, Channels);
        if (E.InFlight()) { continue; }
#if !UE_BUILD_SHIPPING && !UE_SERVER
        if (!OrdnanceReviewPath.IsEmpty() && !(ReviewedFirstLanding[Slot - 1] & OwnerBit))
        {
            ReviewedFirstLanding[Slot - 1] |= OwnerBit;
            UE_LOG(LogTemp, Display, TEXT("Skirmball first landing seat=%d slot=%d textureReady=%d"), E.Owner, Slot, Texture != nullptr);
        }
#endif
        DrawCapacity(Texture, Project(E.Ground.X, E.Ground.Y), Scale);
    }
    for (int I = 0; I < Frame.Players.Num() && I < UE_ARRAY_COUNT(LocalSlots); ++I)
    {
        const float PoseTime = Painted[I].Remote ? float(View.MotionTick / 60.) : MatchSeconds;
        Drawing->Present(I, *RigTextures[I], PoseSockets[I], Painted[I].Remote ? PoseTime : MAX_flt);
        Effects.DrawMuzzle(*this, I, View, Match, PoseSockets[I],
                           Project(Positions[I].X, Positions[I].Y + Painted[I].JumpHeight), Scale, PoseTime, Behind);
    }
    for (int I = 0; I < Frame.Players.Num() && I < UE_ARRAY_COUNT(LocalSlots); ++I)
    {
        const bool bHome = I < Frame.HomeSize;
        const uint8 Pose = Frame.Pose[I];
#if !UE_BUILD_SHIPPING && !UE_SERVER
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
        if (!Match && Painted[I].DashTravel > .001f && !(Pose & 4) && !(Frame.Gestures[I].Effects & 64))
        {
            FCourtEffects::DrawDash(*Canvas, Athlete, Painted[I].DashHeading, Painted[I].DashTravel, Scale);
        }
        if (Camera.Shows(Positions[I], false, bHome ? 0 : 1))
        {
#if !UE_BUILD_SHIPPING && !UE_SERVER
            if (GetNetMode() == NM_Client && LocalSlots[I] == 0)
            {
                const bool bTrailVisible = !(Pose & 4) && !(Frame.Gestures[I].Effects & 64) && !Painted[I].DashHeading.IsNearlyZero();
                Probe.RecordOwner(I, Positions[I], bTrailVisible ? Painted[I].DashTravel : 0.f);
            }
#endif
            const float Width = FChallengerDrawing::Side / FChallengerDrawing::PixelsPerMeter;
            const auto& Gesture = View.PlayerGesture(I);
            const bool Down = (Gesture.Effects & 64) != 0;
            const float DownAge = Standalone ? Standalone->Player(I).DownAge : View.Age(Gesture.KnockoutTick);
            const float Fall = FMath::SmoothStep(0.f, 1.f, (DownAge - .045f) / .265f);
            const float Lift = Down ? (DownAge < .31f ? .13f * FMath::Sin(PI * Fall) : 0.f) : Painted[I].JumpHeight;
            const auto Corner = Project(Positions[I].X - Width*.5f, Positions[I].Y + Lift + Width*.5f);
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
            const auto& Scan = Rescue.Patient(I);
            if (Down) { Rescue.DrawImpact(*this, Gesture, DownAge, Camera.Origin(), Scale); }
            const bool Visible = !(Gesture.Effects & 128) || (Scan.bDelivery && Scan.Active());
#if !UE_BUILD_SHIPPING && !UE_SERVER
            const float BodyPixels = Width * Scale;
            if (Visible && Painted[I].Remote && Painted[I].Ready && !(Pose & 4) && Probe.IsTracing() &&
                Corner.X < Canvas->SizeX && Corner.Y < Canvas->SizeY && Corner.X + BodyPixels > 0 && Corner.Y + BodyPixels > 0)
            {
                float UploadedSeconds;
                const auto* Pixels = Drawing->UploadedPixels(I, UploadedSeconds);
                if (auto* Trace = Probe.Receiving())
                {
                    Trace->Observe(I, UploadedSeconds, Pixels, Down, Scan.bDelivery && Scan.Active(), Drawing->PaintedInputIndex(I));
                }
                Probe.RecordRemoteRig(I, Drawing->CarriesBall(I), Painted[I].Settled, View.RefillRate < 1., Gesture.Effects,
                    Positions[I], UploadedSeconds, Drawing->LatestCompleted(I), Painted[I].Time, Drawing->UploadStatus(I));
            }
            if (Down && Probe.IsTracing() && Painted[I].bVisible && Painted[I].Ready)
            {
                Probe.RecordPatient(I, Gesture.KnockoutTick, View.Tick, DownAge, Painted[I].Remote, Visible,
                    !!(Gesture.Effects & 128), Painted[I].Settled, Scan, *Drawing);
                if (Probe.WantsDeliveryImages() && Painted[I].Remote && Visible && Scan.bDelivery && Scan.Active())
                {
                    Probe.CaptureDelivery(I, Gesture.KnockoutTick, View.Tick, Scan.Progress, Athlete, Scale, {Canvas->SizeX, Canvas->SizeY});
                }
            }
#endif
            if (Visible)
            {
                const float UVInset = Drawing->TransparentUVInset(I);
                const float UVSpan = 1.f - 2.f * UVInset;
                const float FullWidth = Width * Scale;
                const float DrawWidth = FullWidth * UVSpan;
                const FVector2D DrawCorner = Corner + FVector2D(FullWidth * UVInset, FullWidth * UVInset);
                if (!Light.DrawActor(*Canvas, I, *RigTextures[I], DrawCorner, DrawWidth, Positions[I], Width,
                                     Down ? &Scan : nullptr, DownAge, bHome, UVInset))
                {
                    DrawTexture(RigTextures[I], DrawCorner.X, DrawCorner.Y, DrawWidth, DrawWidth,
                                UVInset, 1.f - UVInset, UVSpan, -UVSpan, FLinearColor::White);
                }
            }
        }
        if ((Pose & 32) && !(Pose & 4))
        {
            Markers.DrawCoverRing(*this, Athlete, StatusDiameter, bHome);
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
                CaptureHealing(Frame, Athlete, StatusDiameter, Controller->GetSeat());
            }
        }
#endif
    }
    Rescue.DrawVehicles(*this, *Canvas, Scale);
    Stadium.DrawFleetShutters(*Canvas, Camera.Origin(), Scale);
    MatchBall.DrawSlipstream(*this);
    Stadium.DrawLockerShutters(*Canvas, Camera.Origin(), Scale);
    MatchBall.DrawShell(*this);
    for (const auto& E : Emitters)
    {
        if (E.InFlight()) { Effects.DrawThrownDevice(*this, Project(E.Ground.X, E.Ground.Y), Scale, E.bMobile, E.Flight); }
    }
    if (Match) { Effects.DrawProjectiles(Field, *Match, Camera.Origin(), Scale, Fraction); }
    else { Effects.DrawProjectiles(Field, View, Camera.Origin(), Scale); }
    Fleet.DrawOrdnance(*this, Field, View, Match, Camera.Origin(), Scale, Fraction, EOrdnanceLayer::Projectile);
    Assists.Draw(*Canvas, Camera.Origin(), Scale, true);
    Fleet.DrawOrdnance(*this, Field, View, Match, Camera.Origin(), Scale, Fraction, EOrdnanceLayer::Impact);
    Effects.DrawContacts(*this, Field, View, Match, Camera.Origin(), Scale);
    for (int I = 0; I < Frame.Gestures.Num(); ++I)
    {
        const auto& Gesture = View.PlayerGesture(I);
        if (!(Gesture.Effects & 64)) { continue; }
        const float Age = Standalone ? Standalone->Player(I).DownAge - Behind : View.Age(Gesture.KnockoutTick);
        Rescue.DrawStamp(*this, Project(Positions[I].X, Positions[I].Y), Age, Scale, I < Frame.HomeSize);
    }
    for (int I = 0; I < Frame.Gestures.Num(); ++I)
    {
        const auto& G = Frame.Gestures[I];
        if (!G.Boundary) { continue; }
        const auto& Next = View.To.Gestures.IsValidIndex(I) ? View.To.Gestures[I] : G;
        const auto End = Next.Boundary == G.Boundary && Next.RecoilStart == G.RecoilStart
            ? FMath::Lerp(FVector2D(G.RecoilEnd), FVector2D(Next.RecoilEnd), double(View.Fraction)) : FVector2D(G.RecoilEnd);
        FCourtEffects::DrawBoundaryWave(*this, Project(G.RecoilStart.X * .01f, G.RecoilStart.Y * .01f), Project(End.X * .01f, End.Y * .01f),
            -View.Age(G.TrailEndTick), FChallengerMarkers::TeamColor(I < Frame.HomeSize), Scale);
    }
    Effects.DrawDamageLabels(*this, Scale);
    Lockers.DrawPartitions(*this, *Canvas, DebugCanvas, Camera, Frame, RigTextures, CapacityIcons, Positions, Stadium,
                           Markers, LocalSlots, Recovery, FChallengerMarkers::StatusDiameter(MatchSeconds));
    if (LocalMode && LocalMode->LocalPhase() == ELocalMatchPhase::Preparation) { return; }
    FVector2D HudBall = View.BallPosition();
    if (Standalone)
    {
        const auto Sample = Standalone->SampleLocalBall(Fraction);
        HudBall = FVector2D(Sample.Position.X, Sample.Position.Y);
    }
#if !UE_BUILD_SHIPPING && !UE_SERVER
    const double RosterAt = Probe.IsTracing() ? FPlatformTime::Seconds() : 0.;
#endif
    DrawRoster(View, LocalSlots, Positions, HudBall);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    if (RosterAt > 0.)
    {
        const auto* Controller = Cast<AMatchController>(PlayerOwner);
        Probe.RecordDrawingCost(FrameStartedAt, RosterAt, Controller ? Controller->VisiblePerformancePeakMs() : -1.f);
    }
    if (!LockerReviewPath.IsEmpty()) { CaptureLocker(Frame); }
    if (!OrdnanceReviewPath.IsEmpty())
    {
        CaptureOrdnance(View);
        if (!Match) { CaptureDeployments(View); }
    }
#endif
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
    DrawCapacity(UpdateCapacity(Seat, 0, Channels), Center, Scale);
}

UTexture2D* AArenaHud::UpdateCapacity(int Seat, int Slot, const float (&Channels)[32])
{
    constexpr int Sizes[] = {150, 156, 90};
    const int Side = Sizes[Slot];
    if (Seat < 0 || Seat >= Skirmball::FSportMatch::MaxPlayers) { return nullptr; }
    auto& DrawingForSlot = FieldDrawings[Slot];
    if (!DrawingForSlot) { DrawingForSlot = MakeShared<FChallengerDrawing>(TEXT("ChallengerEffects.txt"), Side, CapacityPixelsPerMeter); }
    const int Index = Slot * Skirmball::FSportMatch::MaxPlayers + Seat;
    if (!FieldTextures.IsValidIndex(Index)) { FieldTextures.SetNum(Index+1); }
    auto& Texture = FieldTextures[Index];
    if (!Texture)
    {
        Texture = UTexture2D::CreateTransient(Side, Side, PF_R8G8B8A8);
        Texture->NeverStream = true;
        Texture->UpdateResource();
    }
    return DrawingForSlot->DrawEffect(Seat, Channels, *Texture) ? Texture.Get() : nullptr;
}

void AArenaHud::DrawCapacity(UTexture2D* Texture, FVector2D Center, float Scale)
{
    if (!Texture) { return; }
    const float Width = Texture->GetSizeX() / CapacityPixelsPerMeter * Scale;
    DrawTexture(Texture, Center.X - Width*.5f, Center.Y - Width*.5f, Width, Width, 0, 1, 1, -1, FLinearColor::White);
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

void AArenaHud::CaptureHealing(const FMatchFrame& Frame, FVector2D Center, float Diameter, int OwnerSeat)
{
    const uint32 Tick = Frame.Tick;
    const auto& Gesture = Frame.Gestures[0];
    const bool Active = (Gesture.Effects & 16) != 0;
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
    const FString Metadata = FString::Printf(TEXT("%u %d %d %.4f %.4f %.4f %u %u %u"), Tick, OwnerSeat, int(Active),
        Center.X, Center.Y, Diameter, uint32(Gesture.HealMount), uint32(Gesture.HealDose), uint32(Frame.Status[0]));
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
