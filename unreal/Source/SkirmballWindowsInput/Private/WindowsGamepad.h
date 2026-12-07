#pragma once

#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GenericPlatform/IInputInterface.h"
#include <SDL3/SDL_gamepad.h>

class FWindowsGamepad
{
public:
    explicit FWindowsGamepad(SDL_Gamepad* InPad);
    void Disconnect(FGenericApplicationMessageHandler& Handler);
    void ApplyButton(FGenericApplicationMessageHandler& Handler, SDL_GamepadButton Button, bool bDown);
    void ApplyAxisButtons(FGenericApplicationMessageHandler& Handler, SDL_GamepadAxis Axis, int16 Value);
    void Sample(FGenericApplicationMessageHandler& Handler, bool bAcceptInput, double Time);
    void Release(FGenericApplicationMessageHandler& Handler);
    void Rumble(float Low, float High);
    void SetMotor(FForceFeedbackChannelType Channel, float Value);
    FPlatformUserId User() const { return PlatformUser; }

private:
    struct FButtonState { bool bDown = false; double NextRepeat = 0.; };
    void SetButton(FGenericApplicationMessageHandler& Handler, FName Key, bool bDown);

    SDL_Gamepad* Pad;
    FPlatformUserId PlatformUser;
    FInputDeviceId InputDevice;
    TMap<FName, FButtonState> Buttons;
    float LastAnalog[SDL_GAMEPAD_AXIS_COUNT] = {};
    uint16 LowMotor = 0;
    uint16 HighMotor = 0;
};
