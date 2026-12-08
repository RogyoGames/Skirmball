#include "VirtualGamepadReview.h"

#if !UE_BUILD_SHIPPING
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void FVirtualGamepadReview::Start()
{
    FString Mode;
    if (!FParse::Value(FCommandLine::Get(), TEXT("SkirmballVirtualPad="), Mode)) { return; }
    if (Mode != TEXT("Local") && Mode != TEXT("Network")) { return; }
    bPreparation = Mode == TEXT("Local");
    SDL_VirtualJoystickDesc Description;
    SDL_INIT_INTERFACE(&Description);
    Description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    Description.name = "Skirmball verification controller";
    Description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    Description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    Id = SDL_AttachVirtualJoystick(&Description);
    if (Id) { Joystick = SDL_OpenJoystick(Id); }
}

void FVirtualGamepadReview::Update(double Time)
{
    if (!Joystick) { return; }
    if (!bPreparation && !FApp::HasFocus())
    {
        StartTime = 0.;
    }
    else if (StartTime == 0.)
    {
        StartTime = Time;
    }
    const double Age = StartTime > 0. ? Time - StartTime : 0.;
    SDL_SetJoystickVirtualButton(Joystick, SDL_GAMEPAD_BUTTON_DPAD_UP, bPreparation && Age > 5. && Age < 5.4);
    SDL_SetJoystickVirtualButton(Joystick, SDL_GAMEPAD_BUTTON_START, bPreparation && Age > 7. && Age < 7.4);
    const bool bMove = Age > 10. && Age < 16.;
    SDL_SetJoystickVirtualAxis(Joystick, SDL_GAMEPAD_AXIS_LEFTX, bMove ? 24576 : 0);
    SDL_SetJoystickVirtualAxis(Joystick, SDL_GAMEPAD_AXIS_LEFTY, bMove ? -16384 : 0);
    SDL_SetJoystickVirtualButton(Joystick, SDL_GAMEPAD_BUTTON_EAST, Age > 12. && Age < 12.5);
    if (!bPreparation)
    {
        SDL_SetJoystickVirtualAxis(Joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, Age > 13. && Age < 14. ? 32767 : -32768);
    }
}

void FVirtualGamepadReview::Stop()
{
    if (Joystick) { SDL_CloseJoystick(Joystick); }
    if (Id) { SDL_DetachVirtualJoystick(Id); }
}
#endif
