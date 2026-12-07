#pragma once
#if !UE_BUILD_SHIPPING
#include <SDL3/SDL_gamepad.h>

class FVirtualGamepadReview
{
public:
    void Start();
    void Update(double Time);
    void Stop();
    bool IsActive() const { return Joystick != nullptr; }
    bool Owns(SDL_JoystickID Candidate) const { return Candidate == Id; }

private:
    SDL_JoystickID Id = 0;
    SDL_Joystick* Joystick = nullptr;
    bool bPreparation = false;
    double StartTime = 0.;
};
#endif
