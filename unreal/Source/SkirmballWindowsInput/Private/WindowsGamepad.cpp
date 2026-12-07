#include "WindowsGamepad.h"

#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "HAL/PlatformTime.h"

DEFINE_LOG_CATEGORY_STATIC(LogSkirmballGamepad, Log, All);

namespace
{
FName HardwareName(SDL_Gamepad* Pad)
{
    switch (SDL_GetGamepadType(Pad))
    {
        case SDL_GAMEPAD_TYPE_PS5: return TEXT("DualSense");
        case SDL_GAMEPAD_TYPE_PS3:
        case SDL_GAMEPAD_TYPE_PS4: return TEXT("PlayStation");
        case SDL_GAMEPAD_TYPE_XBOX360:
        case SDL_GAMEPAD_TYPE_XBOXONE: return TEXT("Xbox");
        default: return TEXT("Gamepad");
    }
}

FName ButtonKey(SDL_GamepadButton Button)
{
    using K = FGamepadKeyNames;
    switch (Button)
    {
        case SDL_GAMEPAD_BUTTON_SOUTH: return K::FaceButtonBottom;
        case SDL_GAMEPAD_BUTTON_EAST: return K::FaceButtonRight;
        case SDL_GAMEPAD_BUTTON_WEST: return K::FaceButtonLeft;
        case SDL_GAMEPAD_BUTTON_NORTH: return K::FaceButtonTop;
        case SDL_GAMEPAD_BUTTON_BACK: return K::SpecialLeft;
        case SDL_GAMEPAD_BUTTON_START: return K::SpecialRight;
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return K::LeftThumb;
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return K::RightThumb;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return K::LeftShoulder;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return K::RightShoulder;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return K::DPadUp;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return K::DPadDown;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return K::DPadLeft;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return K::DPadRight;
        default: return NAME_None;
    }
}

float AnalogValue(SDL_GamepadAxis Axis, int16 Raw)
{
    const float Value = Raw < 0 ? Raw / 32768.f : Raw / 32767.f;
    if (Axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || Axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) { return FMath::Max(Value, 0.f); }
    return Axis == SDL_GAMEPAD_AXIS_LEFTY || Axis == SDL_GAMEPAD_AXIS_RIGHTY ? -Value : Value;
}
}

FWindowsGamepad::FWindowsGamepad(SDL_Gamepad* InPad) : Pad(InPad)
{
    auto& Mapper = IPlatformInputDeviceMapper::Get();
    PlatformUser = Mapper.GetPlatformUserForNewlyConnectedDevice();
    InputDevice = Mapper.AllocateNewInputDeviceId();
    FInputDeviceDescriptor Descriptor;
    Descriptor.HardwareDeviceHandle = InputDevice;
    Descriptor.InputDeviceName = TEXT("SkirmballWindowsInput");
    Descriptor.HardwareDeviceIdentifier = HardwareName(Pad);
    FInputDeviceRegistry::RegisterDevice(Descriptor);
    Mapper.Internal_MapInputDeviceToUser(InputDevice, PlatformUser, EInputDeviceConnectionState::Connected);
    UE_LOG(LogSkirmballGamepad, Display, TEXT("Connected %s vid=%04x pid=%04x transport=%d user=%d device=%d"),
        *Descriptor.HardwareDeviceIdentifier.ToString(), SDL_GetGamepadVendor(Pad), SDL_GetGamepadProduct(Pad),
        int(SDL_GetGamepadConnectionState(Pad)), PlatformUser.GetInternalId(), InputDevice.GetId());
}

void FWindowsGamepad::Disconnect(FGenericApplicationMessageHandler& Handler)
{
    Release(Handler);
    auto& Mapper = IPlatformInputDeviceMapper::Get();
    Mapper.Internal_MapInputDeviceToUser(InputDevice, Mapper.GetUserForUnpairedInputDevices(), EInputDeviceConnectionState::Disconnected);
    FInputDeviceRegistry::RemoveDevice(InputDevice);
    UE_LOG(LogSkirmballGamepad, Display, TEXT("Disconnected user=%d device=%d"), PlatformUser.GetInternalId(), InputDevice.GetId());
    SDL_CloseGamepad(Pad);
}

void FWindowsGamepad::SetButton(FGenericApplicationMessageHandler& Handler, FName Key, bool bDown)
{
    if (Key.IsNone()) { return; }
    FButtonState& State = Buttons.FindOrAdd(Key);
    if (State.bDown == bDown) { return; }
    State.bDown = bDown;
    if (bDown)
    {
        State.NextRepeat = FPlatformTime::Seconds() + .4;
        Handler.OnControllerButtonPressed(Key, PlatformUser, InputDevice, false);
    }
    else { Handler.OnControllerButtonReleased(Key, PlatformUser, InputDevice, false); }
}

void FWindowsGamepad::ApplyButton(FGenericApplicationMessageHandler& Handler, SDL_GamepadButton Button, bool bDown)
{
    SetButton(Handler, ButtonKey(Button), bDown);
}

void FWindowsGamepad::ApplyAxisButtons(FGenericApplicationMessageHandler& Handler, SDL_GamepadAxis Axis, int16 Raw)
{
    using K = FGamepadKeyNames;
    static const FName Positive[] = { K::LeftStickRight, K::LeftStickUp, K::RightStickRight, K::RightStickUp,
        K::LeftTriggerThreshold, K::RightTriggerThreshold };
    static const FName Negative[] = { K::LeftStickLeft, K::LeftStickDown, K::RightStickLeft, K::RightStickDown };
    if (Axis < 0 || Axis >= SDL_GAMEPAD_AXIS_COUNT) { return; }
    const float Value = AnalogValue(Axis, Raw);
    const bool bStick = int(Axis) < UE_ARRAY_COUNT(Negative);
    SetButton(Handler, Positive[Axis], Value > (bStick ? .5f : .12f));
    if (bStick) { SetButton(Handler, Negative[Axis], Value < -.5f); }
}

void FWindowsGamepad::Sample(FGenericApplicationMessageHandler& Handler, bool bAcceptInput, double Time)
{
    using K = FGamepadKeyNames;
    static const FName Keys[] = {K::LeftAnalogX, K::LeftAnalogY, K::RightAnalogX, K::RightAnalogY, K::LeftTriggerAnalog, K::RightTriggerAnalog};
    for (int I = 0; I < SDL_GAMEPAD_AXIS_COUNT; ++I)
    {
        const auto Axis = static_cast<SDL_GamepadAxis>(I);
        const float Value = bAcceptInput ? AnalogValue(Axis, SDL_GetGamepadAxis(Pad, Axis)) : 0.f;
        const bool bStick = I < int(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
        const float Rested = FMath::Abs(Value) < (bStick ? .04f : .005f) ? 0.f : Value;
        if (Rested != 0.f || LastAnalog[I] != 0.f)
        {
            Handler.OnControllerAnalog(Keys[I], PlatformUser, InputDevice, Rested);
            LastAnalog[I] = Rested;
        }
    }
    for (auto& Pair : Buttons)
    {
        if (bAcceptInput && Pair.Value.bDown && Time >= Pair.Value.NextRepeat)
        {
            Pair.Value.NextRepeat = Time + .1;
            Handler.OnControllerButtonPressed(Pair.Key, PlatformUser, InputDevice, true);
        }
    }
}

void FWindowsGamepad::Release(FGenericApplicationMessageHandler& Handler)
{
    for (auto& Pair : Buttons)
    {
        if (Pair.Value.bDown) { Handler.OnControllerButtonReleased(Pair.Key, PlatformUser, InputDevice, false); }
    }
    Buttons.Reset();
    Sample(Handler, false, 0.);
    Rumble(0.f, 0.f);
}

void FWindowsGamepad::SetMotor(FForceFeedbackChannelType Channel, float Value)
{
    const bool bLow = Channel == FForceFeedbackChannelType::LEFT_LARGE || Channel == FForceFeedbackChannelType::RIGHT_LARGE;
    Rumble(bLow ? Value : LowMotor / 65535.f, bLow ? HighMotor / 65535.f : Value);
}

void FWindowsGamepad::Rumble(float Low, float High)
{
    const uint16 NewLow = FMath::RoundToInt(FMath::Clamp(Low, 0.f, 1.f) * 65535.f);
    const uint16 NewHigh = FMath::RoundToInt(FMath::Clamp(High, 0.f, 1.f) * 65535.f);
    if (NewLow == LowMotor && NewHigh == HighMotor) { return; }
    LowMotor = NewLow;
    HighMotor = NewHigh;
    SDL_RumbleGamepad(Pad, LowMotor, HighMotor, (LowMotor || HighMotor) ? SDL_MAX_UINT32 : 0);
}
