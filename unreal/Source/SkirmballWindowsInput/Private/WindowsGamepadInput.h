#pragma once

#include "IInputDevice.h"
#include "WindowsGamepad.h"
#include <SDL3/SDL_events.h>
#if !UE_BUILD_SHIPPING
#include "Tests/VirtualGamepadReview.h"
#endif

class FWindowsGamepadInput final : public IInputDevice
{
public:
    explicit FWindowsGamepadInput(const TSharedRef<FGenericApplicationMessageHandler>& InHandler);
    ~FWindowsGamepadInput() override;
    bool IsGamepadAttached() const override { return !Pads.IsEmpty(); }
    void Tick(float) override {}
    void SendControllerEvents() override;
    void SetMessageHandler(const TSharedRef<FGenericApplicationMessageHandler>& InHandler) override { Handler = InHandler; }
    bool Exec(UWorld*, const TCHAR*, FOutputDevice&) override { return false; }
    void SetChannelValue(int32 ControllerId, FForceFeedbackChannelType Channel, float Value) override;
    void SetChannelValues(int32 ControllerId, const FForceFeedbackValues& Values) override;

private:
    void Connect(SDL_JoystickID Id);
    void Handle(const SDL_Event& Event, bool bFocused);
    FWindowsGamepad* FindController(int32 ControllerId);

    TSharedRef<FGenericApplicationMessageHandler> Handler;
    TMap<SDL_JoystickID, FWindowsGamepad> Pads;
    bool bHadFocus = false;
#if !UE_BUILD_SHIPPING
    FVirtualGamepadReview Review;
#endif
};
