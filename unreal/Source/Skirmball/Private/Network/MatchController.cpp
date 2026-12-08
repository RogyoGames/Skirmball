#include "MatchController.h"
#include "MatchState.h"
#include "PracticeOpponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "../Presentation/MatchMenu.h"
#include "../Presentation/ArenaHud.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include "../Match/SportMatch.h"
#include "../Match/ArenaGameMode.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"

namespace
{
// Command numbers wrap on long-lived connections. Distances below half the sequence space are forward.
bool IsNewerCommand(uint32 Sample, uint32 Receipt)
{
    const uint32 Distance = Sample - Receipt;
    return Distance != 0 && Distance < (1u << 31);
}
}

void AMatchController::ReceivedPlayer()
{
    Super::ReceivedPlayer();
    DebugOverlay.InitializePerformance(*this);
}

void AMatchController::BeginPlay()
{
    Super::BeginPlay();
    DebugOverlay.InitializePerformance(*this);
    Pending.Reserve(32);
}

void AMatchController::ToggleMenu()
{
    if (Menu.IsValid()) { FMatchMenu::Close(*this, Menu); }
    else { Menu = FMatchMenu::Open(*this); }
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Skirmball connected menu open=%d seat=%d"),int(Menu.IsValid()),int(Seat));
#endif
}

void AMatchController::ClearRoundInput()
{
    History.Reset();
    Pending.Reset();
    Continuous = {};
    SendAccumulator = 0;
    Held = Pressed = Released = 0;
    FocusWasDown = PendingFocusPress = false;
    QuietTicks = 0;
    Acknowledged = NextSequence - 1;
    FlushPressedKeys();
}

void AMatchController::SyncLocalMenu()
{
    if (!GetLocalPlayer() || GetLocalPlayer()->GetIndexInGameInstance() != 0) { return; }
    const auto* Mode = GetWorld()->GetAuthGameMode<AArenaGameMode>();
    if (!Mode || GetNetMode() != NM_Standalone) { return; }
    const auto Phase = Mode->LocalPhase();
    if (DisplayedLocalPhase == static_cast<int>(Phase)) { return; }
    if (Menu) { FMatchMenu::Close(*this, Menu); }
    if (Phase != ELocalMatchPhase::Playing)
    {
        Menu = FMatchMenu::OpenLocal(*this);
        if (!Menu) { return; }
    }
    DisplayedLocalPhase = static_cast<int>(Phase);
}

void AMatchController::EndPlay(const EEndPlayReason::Type Reason)
{
    DebugOverlay.Remove(*this);
    if (Menu) { FMatchMenu::Close(*this, Menu); }
    Super::EndPlay(Reason);
}

void AMatchController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (!IsLocalController()) { return; }
    if (!Menu && WasInputKeyJustPressed(EKeys::F1)) { ToggleHelp(); }
    if (GetNetMode() == NM_Standalone)
    {
        auto* Mode = GetWorld()->GetAuthGameMode<AArenaGameMode>();
        if (Mode)
        {
            if (WasInputKeyJustPressed(EKeys::Escape)) { Mode->ReturnToPreparation(); }
            else if (Mode->LocalPhase() == ELocalMatchPhase::Preparation && (WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))) { Mode->StartLocalRound(false); }
            else if (WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)) { Mode->ToggleLocalPause(); }
            SyncLocalMenu();
            if (Mode->LocalPhase() != ELocalMatchPhase::Playing) { return; }
        }
    }
    if (Seat < 0) { return; }
#if !UE_BUILD_SHIPPING
    if (!bSeatProbeStarted && GetLocalPlayer() && GetLocalPlayer()->GetIndexInGameInstance() == 0)
    {
        bSeatProbeStarted = true;
        FString Ordering;
        if (FParse::Value(FCommandLine::Get(), TEXT("SkirmballSeatProbe="), Ordering))
        {
            auto* Instance = GetGameInstance();
            for (int I = 1; Instance && I < FMath::Min(4, Ordering.Len()); ++I)
            {
                FString Error;
                if (!Instance->CreateLocalPlayer(-1, Error, true)) { UE_LOG(LogTemp, Error, TEXT("Skirmball seat probe: %s"), *Error); break; }
            }
        }
    }
#endif
    if (GetNetMode() != NM_Standalone && (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))) { ToggleMenu(); }
    float X = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    float Y = GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
    const float Walk = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift) ? .54f : 1.f;
    const FVector2D Keys(
        (IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) - (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Q) || IsInputKeyDown(EKeys::Left)),
        (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Z) || IsInputKeyDown(EKeys::Up)) - (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down)));
    if (!Keys.IsNearlyZero())
    {
        const FVector2D Move = Keys.GetSafeNormal() * Walk;
        X = Move.X;
        Y = Move.Y;
    }
    FVector2D Aim(GetInputAnalogKeyState(EKeys::Gamepad_RightX), GetInputAnalogKeyState(EKeys::Gamepad_RightY));
    Aim += FVector2D(IsInputKeyDown(EKeys::L) - IsInputKeyDown(EKeys::J), IsInputKeyDown(EKeys::I) - IsInputKeyDown(EKeys::K));
    float Focus = IsInputKeyDown(EKeys::V) || IsInputKeyDown(EKeys::RightMouseButton) ? 1.f : GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
    if (!Menu && (IsInputKeyDown(EKeys::LeftMouseButton) || IsInputKeyDown(EKeys::RightMouseButton)))
    {
        const auto* State = GetWorld()->GetGameState<AMatchState>();
        int Width = 0, Height = 0;
        float MouseX = 0, MouseY = 0;
        GetViewportSize(Width, Height);
        if (State && Width && Height && GetMousePosition(MouseX, MouseY) && State->GetFrame().Players.IsValidIndex(Seat))
        {
            if (const auto* Hud = AArenaHud::SharedViewport(*this))
            {
                const FVector2D Cursor = Hud->ScreenToCourt({MouseX,MouseY});
                Skirmball::FChallengerPose Pose;
                const FVector2D Athlete = PredictLocalPose(Pose) ? FVector2D(Pose.Position.X,Pose.Position.Y)
                    : FVector2D(State->GetFrame().Players[Seat])*.01;
                Aim = (Cursor-Athlete).GetSafeNormal();
            }
        }
    }
    if (Aim.SizeSquared() < .0225) { Aim = FVector2D::ZeroVector; }
    else if (Focus < .13f) { Focus = .55f; }
    struct FBinding { FKey Key; FKey Pad; uint8 Action; };
    static const FBinding Bindings[] = {
        {EKeys::X, EKeys::Gamepad_FaceButton_Bottom, Skirmball::Pass},
        {EKeys::T, EKeys::Gamepad_FaceButton_Top, Skirmball::Through},
        {EKeys::F, EKeys::Gamepad_FaceButton_Left, Skirmball::Shot},
        {EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Right, Skirmball::Dash},
        {EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger, Skirmball::Fire},
        {EKeys::G, EKeys::Gamepad_RightThumbstick, Skirmball::Clear},
        {EKeys::B, EKeys::Gamepad_LeftShoulder, Skirmball::CycleLeft},
        {EKeys::N, EKeys::Gamepad_RightShoulder, Skirmball::CycleRight}
    };
    uint8 Now = 0;
    for (const FBinding& Binding : Bindings)
    {
        if (IsInputKeyDown(Binding.Key) || IsInputKeyDown(Binding.Pad)) { Now |= Binding.Action; }
        if (WasInputKeyJustPressed(Binding.Key) || WasInputKeyJustPressed(Binding.Pad)) { Pressed |= Binding.Action; }
        if (WasInputKeyJustReleased(Binding.Key) || WasInputKeyJustReleased(Binding.Pad)) { Released |= Binding.Action; }
    }
    if (IsInputKeyDown(EKeys::C)) { Now |= Skirmball::Fire; }
    if (WasInputKeyJustPressed(EKeys::C)) { Pressed |= Skirmball::Fire; }
    if (WasInputKeyJustReleased(EKeys::C)) { Released |= Skirmball::Fire; }
#if !UE_BUILD_SHIPPING
    static const bool HealingReview = FParse::Param(FCommandLine::Get(), TEXT("SkirmballHealingReview"));
    static const bool MotionReview = FParse::Param(FCommandLine::Get(), TEXT("SkirmballNetworkMotion"));
    if (MotionReview && Seat == 0)
    {
        const float Time = NextSequence * (.8f / 60.f);
        X = FMath::Cos(Time);
        Y = FMath::Sin(Time);
    }
    if (HealingReview && Seat == 0)
    {
        if (NextSequence == 90) { Now |= Skirmball::CycleLeft; }
        const uint32 Phase = NextSequence % 420;
        Focus = (Phase >= 170 && Phase < 185) || (Phase >= 310 && Phase < 325) ? 1.f : 0.f;
        Y = Phase >= 195 && Phase < 255 ? 65.f / 127.f : 0.f;
    }
#endif
    if (Menu.IsValid()) { Aim = {}; Focus = 0; X = 0; Y = 0; Now = 0; Pressed = 0; Released = 0; }
    const bool FocusDown = Focus > .65f;
    if (Menu.IsValid()) { PendingFocusPress = false; }
    else if (!FocusWasDown && (FocusDown || WasInputKeyJustPressed(EKeys::V) || WasInputKeyJustPressed(EKeys::RightMouseButton)))
    {
        PendingFocusPress = true;
    }
    FocusWasDown = FocusDown;
    Pressed |= Now & ~Held;
    Released |= Held & ~Now;
    Held = Now;
    SendAccumulator += DeltaSeconds;
    const double InputPeriod = GetNetMode()==NM_Standalone ? 1.0/120.0 : 1.0/60.0;
    if (SendAccumulator < InputPeriod) { return; }
    SendAccumulator = FMath::Fmod(SendAccumulator, InputPeriod);
    FSeatSample Sample;
    Sample.Sequence = NextSequence++;
    Sample.AimX = FMath::RoundToInt(FMath::Clamp(Aim.X, -1.0, 1.0) * 127.0);
    Sample.AimY = FMath::RoundToInt(FMath::Clamp(Aim.Y, -1.0, 1.0) * 127.0);
    Sample.FocusPressed = PendingFocusPress;
    PendingFocusPress = false;
    Sample.Focus = FMath::RoundToInt(FMath::Clamp(Focus, 0.f, 1.f) * 255.f);
    if (!Menu)
    {
        Sample.Receiver = (IsInputKeyDown(EKeys::E) || IsInputKeyDown(EKeys::Gamepad_DPad_Up) || IsInputKeyDown(EKeys::Gamepad_DPad_Right))
            - (IsInputKeyDown(EKeys::R) || IsInputKeyDown(EKeys::Gamepad_DPad_Down) || IsInputKeyDown(EKeys::Gamepad_DPad_Left));
    }
    Sample.X = FMath::RoundToInt(FMath::Clamp(X, -1.f, 1.f) * 127.f);
    Sample.Y = FMath::RoundToInt(FMath::Clamp(Y, -1.f, 1.f) * 127.f);
#if !UE_BUILD_SHIPPING
    static const bool bTracePhysicalPad = FParse::Param(FCommandLine::Get(), TEXT("SkirmballGamepadTrace"));
    // A dash lasts 235 ms. Sample the replicated pose inside that window even after the button is released.
    if (bTracePhysicalPad && (Pressed || Released || Sample.Sequence % 3 == 0))
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball gamepad seat=%d seq=%u ack=%u stick=%.3f,%.3f move=%d,%d dash=%d held=%u pressed=%u released=%u menu=%d focused=%d"),
            int(Seat), Sample.Sequence, Acknowledged, GetInputAnalogKeyState(EKeys::Gamepad_LeftX),
            GetInputAnalogKeyState(EKeys::Gamepad_LeftY), int(Sample.X), int(Sample.Y), int(IsInputKeyDown(EKeys::Gamepad_FaceButton_Right)),
            uint32(Held), uint32(Pressed), uint32(Released), int(Menu.IsValid()), int(FApp::HasFocus()));
        const auto* State = GetWorld()->GetGameState<AMatchState>();
        if (State && State->GetFrame().Gestures.IsValidIndex(Seat))
        {
            const FMatchFrame& Frame = State->GetFrame();
            const FChallengerGesture& Gesture = Frame.Gestures[Seat];
            UE_LOG(LogTemp, Display, TEXT("Skirmball observed action seat=%d tick=%u receipt=%u hp=%u pose=%u kit=%u lastShot=%u lastThrow=%u carrier=%d finished=%d"),
                int(Seat), Frame.Tick, Frame.Receipts[Seat], uint32(Frame.Status[Seat]), uint32(Frame.Pose[Seat]),
                uint32(Frame.Equipment[Seat]), uint32(Gesture.LastShot), uint32(Gesture.LastThrow), int(Frame.Carrier), int(Frame.bFinished));
        }
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballInputProbe")))
    {
        if (!HealingReview && !MotionReview && !Menu.IsValid())
        {
            Sample.X = (Sample.Sequence / 90) % 2 == 0 ? 80 : -80;
            Sample.Y = 20;
            if (Sample.Sequence % 120 == 30) { Pressed |= Skirmball::Dash; }
            if (Sample.Sequence % 120 == 31) { Released |= Skirmball::Dash; }
        }
        if (Sample.Sequence % 120 == 0)
        {
            const auto* State = GetWorld()->GetGameState<AMatchState>();
            UE_LOG(LogTemp, Display, TEXT("Skirmball probe seat=%d sequence=%u ack=%u tick=%u"), Seat, Sample.Sequence, Acknowledged, State ? State->GetFrame().Tick : 0u);
        }
    }
#endif
    Sample.Held = Held;
    Sample.Pressed = Pressed;
    Sample.Released = Released;
#if !UE_BUILD_SHIPPING
    static const bool bPractice = FParse::Param(FCommandLine::Get(), TEXT("SkirmballPracticeBot"));
    if (bPractice && GetNetMode() == NM_Client)
    {
        const auto* State = GetWorld()->GetGameState<AMatchState>();
        Sample = PracticeOpponent.Sample(State, Seat, Sample.Sequence);
    }
#endif
    Pressed = Released = 0;
    ServerCommands(History.Record(Sample, Acknowledged));
}

const TArray<FSeatSample>& FOwnerCommandHistory::Record(const FSeatSample& Sample, uint32 Receipt)
{
    Commands.RemoveAll([Receipt](const FSeatSample& Item) { return !IsNewerCommand(Item.Sequence, Receipt); });
    if (Commands.Num() == PredictionCapacity) { Commands.RemoveAt(0, 1, EAllowShrinking::No); }
    Commands.Add(Sample);
    if (Commands.Num() <= PacketCapacity) { return Commands; }
    Packet.Reset();
    Packet.Append(Commands.GetData() + Commands.Num() - PacketCapacity, PacketCapacity);
    return Packet;
}

void AMatchController::ServerCommands_Implementation(const TArray<FSeatSample>& Samples)
{
    if (Seat < 0 || Samples.Num() > FOwnerCommandHistory::PacketCapacity) { return; }
    // A disconnected link can advance the client input clock while the referee holds the seat.
    // Only the elapsed referee ticks expand the accepted jump; the queue and execution rate stay bounded.
    const uint32 ForwardLimit = 1024u + QuietTicks;
    for (const auto& Sample : Samples)
    {
        if (!IsNewerCommand(Sample.Sequence, Acknowledged) || Sample.Sequence - Acknowledged > ForwardLimit ||
            Pending.Num() >= 32) { continue; }
        if (!Pending.ContainsByPredicate([&Sample](const FSeatSample& Other)
            { return Other.Sequence == Sample.Sequence; }))
        {
            Pending.Add(Sample);
        }
    }
    Pending.Sort([this](const FSeatSample& A, const FSeatSample& B) { return A.Sequence - Acknowledged < B.Sequence - Acknowledged; });
}

FSeatSample AMatchController::Consume()
{
    Continuous.Pressed = Continuous.Released = 0;
    Continuous.FocusPressed = false;
    if (!Pending.IsEmpty())
    {
        Continuous = Pending[0];
        Pending.RemoveAt(0, 1, EAllowShrinking::No);
        Acknowledged = Continuous.Sequence;
        QuietTicks = 0;
    }
    else
    {
        if (QuietTicks < (1u << 30)) { ++QuietTicks; }
        if (QuietTicks >= 12)
        {
            Continuous = {};
            Continuous.Sequence = Acknowledged;
        }
    }
    return Continuous;
}

void AMatchController::CaptureCorrection(uint32 Tick, const Skirmball::FChallenger& Body, bool HasBall, bool Finished)
{
    if (!IsLocalController())
    {
        Correction.Capture(Tick, Acknowledged, Body, HasBall, Finished);
    }
}

void AMatchController::OnRep_Correction()
{
    Acknowledged = Correction.Receipt;
}

bool AMatchController::PredictLocalPose(Skirmball::FChallengerPose& Pose, float* MatchSeconds) const
{
    if (HasAuthority() || !Correction.Tick || !IsLocalController())
    {
        return false;
    }

    Skirmball::FChallenger Body;
    Correction.Restore(Body);
    uint32 PredictedTick = Correction.Tick;
    if (Correction.CanMove())
    {
        for (const FSeatSample& Sample : History.ForPrediction())
        {
            if (!IsNewerCommand(Sample.Sequence, Correction.Receipt)) { continue; }
            const Skirmball::FSeatCommand Cmd {{Sample.X/127.f,Sample.Y/127.f}, {Sample.AimX/127.f,Sample.AimY/127.f},
                Sample.Held, Sample.Pressed, Sample.Released, Sample.Receiver, Sample.Focus};
            ++PredictedTick;
            Skirmball::FSportMatch::AdvanceMovement(Body,Cmd,Correction.Carrying());
            Body.Personal.BoostSeconds=FMath::Max(0.f,Body.Personal.BoostSeconds-Skirmball::FSportMatch::StepSeconds);
        }
    }

    const float Fraction = FMath::Clamp(float(SendAccumulator * 60.), 0.f, 1.f);
    if (MatchSeconds) { *MatchSeconds = float((double(PredictedTick) - (Body.bHasPosePair ? 1. - Fraction : 0.)) / 60.); }
    Pose=Skirmball::FChallengerPose::Read(Body);
    if (Body.bHasPosePair)
    {
        Pose=Fraction<.5f ? Skirmball::FChallengerPose::Sample(Body.StartPose,Body.HalfPose,Fraction*2.f)
            : Skirmball::FChallengerPose::Sample(Body.HalfPose,Pose,(Fraction-.5f)*2.f);
    }
    return true;
}

void AMatchController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMatchController, Seat);
    DOREPLIFETIME_CONDITION(AMatchController, Correction, COND_OwnerOnly);
}
