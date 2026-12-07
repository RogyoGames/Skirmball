#include "MatchController.h"
#include "MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "../Presentation/MatchMenu.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include "../Match/SportMatch.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"

void AMatchController::BeginPlay()
{
    Super::BeginPlay();
    History.Reserve(16);
    Pending.Reserve(32);
}

void AMatchController::ToggleMenu()
{
    if (Menu.IsValid()) { FMatchMenu::Close(*this, Menu); }
    else { Menu = FMatchMenu::Open(*this); }
}

void AMatchController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Menu) { FMatchMenu::Close(*this, Menu); }
    Super::EndPlay(Reason);
}

void AMatchController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (!IsLocalController() || Seat < 0) { return; }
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
    if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)) { ToggleMenu(); }
    float X = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    float Y = GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
    const float Walk = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift) ? .54f : 1.f;
    X += Walk * ((IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) - (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Q) || IsInputKeyDown(EKeys::Left)));
    Y += Walk * ((IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Z) || IsInputKeyDown(EKeys::Up)) - (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down)));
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
            const double PixelsPerMeter = FMath::Min(Width / 81.0, Height / 51.0);
            const FVector2D Cursor((MouseX - Width * .5) / PixelsPerMeter, (Height * .5 - MouseY) / PixelsPerMeter);
            Aim = (Cursor - PredictedPosition(State->GetFrame()) * .01).GetSafeNormal();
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
    if (Menu.IsValid()) { Aim = {}; Focus = 0; X = 0; Y = 0; Now = 0; Pressed = 0; Released = 0; }
    Pressed |= Now & ~Held;
    Released |= Held & ~Now;
    Held = Now;
    SendAccumulator += DeltaSeconds;
    if (SendAccumulator < 1.0 / 60.0) { return; }
    SendAccumulator = FMath::Fmod(SendAccumulator, 1.0 / 60.0);
    FSeatSample Sample;
    Sample.Sequence = NextSequence++;
    Sample.AimX = FMath::RoundToInt(FMath::Clamp(Aim.X, -1.0, 1.0) * 127.0);
    Sample.AimY = FMath::RoundToInt(FMath::Clamp(Aim.Y, -1.0, 1.0) * 127.0);
    Sample.Focus = FMath::RoundToInt(FMath::Clamp(Focus, 0.f, 1.f) * 255.f);
    if (!Menu)
    {
        Sample.Receiver = (IsInputKeyDown(EKeys::E) || IsInputKeyDown(EKeys::Gamepad_DPad_Up) || IsInputKeyDown(EKeys::Gamepad_DPad_Right))
            - (IsInputKeyDown(EKeys::R) || IsInputKeyDown(EKeys::Gamepad_DPad_Down) || IsInputKeyDown(EKeys::Gamepad_DPad_Left));
    }
    Sample.X = FMath::RoundToInt(FMath::Clamp(X, -1.f, 1.f) * 127.f);
    Sample.Y = FMath::RoundToInt(FMath::Clamp(Y, -1.f, 1.f) * 127.f);
    if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballInputProbe")))
    {
        Sample.X = (Sample.Sequence / 90) % 2 == 0 ? 80 : -80;
        Sample.Y = 20;
        if (Sample.Sequence % 120 == 30) { Pressed |= Skirmball::Dash; }
        if (Sample.Sequence % 120 == 31) { Released |= Skirmball::Dash; }
        if (Sample.Sequence % 120 == 0)
        {
            const auto* State = GetWorld()->GetGameState<AMatchState>();
            UE_LOG(LogTemp, Display, TEXT("Skirmball probe seat=%d sequence=%u ack=%u tick=%u"), Seat, Sample.Sequence, Acknowledged, State ? State->GetFrame().Tick : 0u);
        }
    }
    Sample.Held = Held;
    Sample.Pressed = Pressed;
    Sample.Released = Released;
    Pressed = Released = 0;
    History.RemoveAll([this](const FSeatSample& Item) { return Item.Sequence <= Acknowledged; });
    if (History.Num() == 16) { History.RemoveAt(0, 1, EAllowShrinking::No); }
    History.Add(Sample);
    ServerCommands(History);
}

void AMatchController::ServerCommands_Implementation(const TArray<FSeatSample>& Samples)
{
    if (Seat < 0 || Samples.Num() > 16) { return; }
    for (const auto& Sample : Samples)
    {
        if (Sample.Sequence <= Acknowledged || Sample.Sequence - Acknowledged > 1024 ||
            Pending.Num() >= 32) { continue; }
        if (!Pending.ContainsByPredicate([&Sample](const FSeatSample& Other)
            { return Other.Sequence == Sample.Sequence; }))
        {
            Pending.Add(Sample);
        }
    }
    Pending.Sort([](const FSeatSample& A, const FSeatSample& B) { return A.Sequence < B.Sequence; });
}

FSeatSample AMatchController::Consume()
{
    Continuous.Pressed = Continuous.Released = 0;
    if (!Pending.IsEmpty())
    {
        Continuous = Pending[0];
        Pending.RemoveAt(0, 1, EAllowShrinking::No);
        Acknowledged = Continuous.Sequence;
        QuietTicks = 0;
    }
    else if (++QuietTicks >= 12)
    {
        Continuous = {};
        Continuous.Sequence = Acknowledged;
        QuietTicks = 12;
    }
    return Continuous;
}

FVector2D AMatchController::PredictedPosition(const FMatchFrame& Frame) const
{
    if (!Frame.Players.IsValidIndex(Seat)) { return {}; }
    const auto Position = Frame.Players[Seat];
    if (HasAuthority() || !Frame.Receipts.IsValidIndex(Seat) || !Frame.Pose.IsValidIndex(Seat) ||
        (Frame.Pose[Seat] & 5) || Frame.Status[Seat] == 0) { return FVector2D(Position); }
    Skirmball::FChallenger Predicted;
    Predicted.Position = {Position.X * .01f, Position.Y * .01f};
    const auto Velocity = Frame.Velocities[Seat];
    Predicted.Velocity = {Velocity.X * .01f, Velocity.Y * .01f};
    const uint32 Receipt = Frame.Receipts[Seat];
    for (const auto& Sample : History)
    {
        if (Sample.Sequence <= Receipt) { continue; }
        const Skirmball::FSeatCommand Cmd {{Sample.X / 127.f, Sample.Y / 127.f}, {Sample.AimX / 127.f, Sample.AimY / 127.f}, Sample.Held, Sample.Pressed, Sample.Released, Sample.Receiver, Sample.Focus};
        Skirmball::FSportMatch::AdvanceMovement(Predicted, Cmd);
    }
    return FVector2D(Predicted.Position.X * 100.f, Predicted.Position.Y * 100.f);
}

void AMatchController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMatchController, Seat);
    DOREPLIFETIME(AMatchController, Acknowledged);
}
