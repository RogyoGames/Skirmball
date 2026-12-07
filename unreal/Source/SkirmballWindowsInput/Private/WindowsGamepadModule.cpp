#include "IInputDeviceModule.h"
#include "WindowsGamepadInput.h"
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>

class FSkirmballWindowsInputModule final : public IInputDeviceModule
{
public:
    TSharedPtr<IInputDevice> CreateInputDevice(const TSharedRef<FGenericApplicationMessageHandler>& Handler) override
    {
        // Unreal owns the native window. SDL collects input and Unreal determines which window has focus.
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        {
            UE_LOG(LogTemp, Error, TEXT("Windows gamepad initialization failed: %s"), UTF8_TO_TCHAR(SDL_GetError()));
            return {};
        }
        return MakeShared<FWindowsGamepadInput>(Handler);
    }
};

IMPLEMENT_MODULE(FSkirmballWindowsInputModule, SkirmballWindowsInput)
