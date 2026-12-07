#include "WindowsGamepadInput.h"

#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include <SDL3/SDL_init.h>

FWindowsGamepadInput::FWindowsGamepadInput(const TSharedRef<FGenericApplicationMessageHandler>& InHandler)
    : Handler(InHandler)
{
#if !UE_BUILD_SHIPPING
    Review.Start();
#endif
    int Count = 0;
    SDL_JoystickID* Devices = SDL_GetGamepads(&Count);
    for (int I = 0; I < Count; ++I) { Connect(Devices[I]); }
    SDL_free(Devices);
}

FWindowsGamepadInput::~FWindowsGamepadInput()
{
    for (auto& Pair : Pads) { Pair.Value.Disconnect(*Handler); }
    Pads.Reset();
#if !UE_BUILD_SHIPPING
    Review.Stop();
#endif
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

void FWindowsGamepadInput::Connect(SDL_JoystickID Id)
{
    if (Pads.Contains(Id)) { return; }
#if !UE_BUILD_SHIPPING
    if (Review.IsActive() && !Review.Owns(Id)) { return; }
#endif
    if (SDL_Gamepad* Pad = SDL_OpenGamepad(Id)) { Pads.Emplace(Id, FWindowsGamepad(Pad)); }
}

void FWindowsGamepadInput::Handle(const SDL_Event& Event, bool bFocused)
{
    switch (Event.type)
    {
        case SDL_EVENT_GAMEPAD_ADDED:
            Connect(Event.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (auto* Pad = Pads.Find(Event.gdevice.which))
            {
                Pad->Disconnect(*Handler);
                Pads.Remove(Event.gdevice.which);
            }
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            if (bFocused)
            {
                if (auto* Pad = Pads.Find(Event.gaxis.which))
                {
                    Pad->ApplyAxisButtons(*Handler, static_cast<SDL_GamepadAxis>(Event.gaxis.axis), Event.gaxis.value);
                }
            }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            if (bFocused)
            {
                if (auto* Pad = Pads.Find(Event.gbutton.which))
                {
                    Pad->ApplyButton(*Handler, static_cast<SDL_GamepadButton>(Event.gbutton.button), Event.gbutton.down);
                }
            }
            break;
        default: break;
    }
}

void FWindowsGamepadInput::SendControllerEvents()
{
    const double Time = FPlatformTime::Seconds();
#if !UE_BUILD_SHIPPING
    Review.Update(Time);
#endif
    const bool bFocused = FApp::HasFocus();
    if (bHadFocus && !bFocused)
    {
        for (auto& Pair : Pads) { Pair.Value.Release(*Handler); }
    }
    bHadFocus = bFocused;
    SDL_PumpEvents();
    SDL_Event Events[64];
    int Count;
    do
    {
        Count = SDL_PeepEvents(Events, UE_ARRAY_COUNT(Events), SDL_GETEVENT,
            SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED);
        for (int I = 0; I < Count; ++I) { Handle(Events[I], bFocused); }
    } while (Count == UE_ARRAY_COUNT(Events));
    for (auto& Pair : Pads) { Pair.Value.Sample(*Handler, bFocused, Time); }
}

FWindowsGamepad* FWindowsGamepadInput::FindController(int32 ControllerId)
{
    const auto User = IPlatformInputDeviceMapper::Get().GetPlatformUserForUserIndex(ControllerId);
    for (auto& Pair : Pads)
    {
        if (Pair.Value.User() == User) { return &Pair.Value; }
    }
    return nullptr;
}

void FWindowsGamepadInput::SetChannelValues(int32 ControllerId, const FForceFeedbackValues& Values)
{
    if (auto* Pad = FindController(ControllerId))
    {
        Pad->Rumble(FMath::Max(Values.LeftLarge, Values.RightLarge), FMath::Max(Values.LeftSmall, Values.RightSmall));
    }
}

void FWindowsGamepadInput::SetChannelValue(int32 ControllerId, FForceFeedbackChannelType Channel, float Value)
{
    if (auto* Pad = FindController(ControllerId)) { Pad->SetMotor(Channel, Value); }
}
