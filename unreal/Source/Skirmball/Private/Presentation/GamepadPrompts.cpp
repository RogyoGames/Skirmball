#include "GamepadPrompts.h"
#if !UE_SERVER
#include "CommonInputSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"

ESportGamepadFamily FGamepadPrompts::Family(const ULocalPlayer* Player)
{
    const auto* Input = Player ? UCommonInputSubsystem::Get(Player) : nullptr;
    FString Pad = Input ? Input->GetCurrentGamepadName().ToString() : FString();
    if (Player && GEngine)
    {
        if (const auto* Devices = GEngine->GetEngineSubsystem<UInputDeviceSubsystem>())
        {
            const auto Device = Devices->GetMostRecentlyUsedHardwareDevice(Player->GetPlatformUserId());
            Pad += Device.HardwareDeviceIdentifier.ToString() + Device.InputClassName.ToString();
        }
    }
    Pad += ANSI_TO_TCHAR(FPlatformProperties::PlatformName());
    if (Pad.Contains(TEXT("Dual")) || Pad.Contains(TEXT("PlayStation")) || Pad.Contains(TEXT("PS5"))) { return ESportGamepadFamily::PlayStation; }
    if (Pad.Contains(TEXT("Xbox")) || Pad.Contains(TEXT("XInput")) || Pad.Contains(TEXT("XSX"))) { return ESportGamepadFamily::Xbox; }
    return ESportGamepadFamily::Unknown;
}
#endif
