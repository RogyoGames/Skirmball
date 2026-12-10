#include "ArenaGameMode.h"
#include "../Network/SportLocalPlayer.h"
#include "Engine/GameInstance.h"
#if !UE_SERVER
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/InputSettings.h"
#endif

void AArenaGameMode::RefreshLocalDevices()
{
#if !UE_SERVER
    auto& Mapper = IPlatformInputDeviceMapper::Get();
    TArray<FInputDeviceId> Connected;
    Mapper.GetAllConnectedInputDevices(Connected);
    auto* Game = GetGameInstance();
    bool Changed = false;
    for (int Index = Game->GetNumLocalPlayers() - 1; Index >= 0; --Index)
    {
        auto* Player = Cast<USportLocalPlayer>(Game->GetLocalPlayers()[Index]);
        if (!Player || !Player->bPadMissing) { continue; }
        if (Index > 0) { Game->RemoveLocalPlayer(Player); Changed = true; }
        else { Player->MatchPad = INPUTDEVICEID_NONE; Player->bPadMissing = false; }
    }
    const auto* Devices = UInputDeviceSubsystem::Get();
    for (const FInputDeviceId Device : Connected)
    {
        const auto Descriptor = FInputDeviceRegistry::FindDescriptor(Device);
        const bool NativeGamepad = Descriptor && Descriptor->InputDeviceName == TEXT("SkirmballWindowsInput");
        if (!NativeGamepad && (!Devices ||
            Devices->GetInputDeviceHardwareIdentifier(Device).PrimaryDeviceType != EHardwareDevicePrimaryType::Gamepad)) { continue; }
        const FPlatformUserId User = Mapper.GetUserForInputDevice(Device);
        if (!User.IsValid()) { continue; }
        auto* Player = Cast<USportLocalPlayer>(Game->FindLocalPlayerFromPlatformUserId(User));
        if (!Player)
        {
            auto* Primary = Cast<USportLocalPlayer>(Game->GetFirstGamePlayer());
            if (Primary && !Primary->MatchPad.IsValid())
            {
                Primary->SetPlatformUserId(User);
                Player = Primary;
            }
            else if (Game->GetNumLocalPlayers() < 4)
            {
                FString Error;
                Player = Cast<USportLocalPlayer>(Game->CreateLocalPlayer(User, Error, true));
                Changed |= Player != nullptr;
            }
        }
        if (Player && !Player->MatchPad.IsValid()) { Player->MatchPad = Device; }
    }
    if (Changed) { AssignLocalSeats(); }
#endif
}

uint8 AArenaGameMode::ActiveLocalMask() const
{
    uint8 Mask = 0;
    for (const ULocalPlayer* Local : GetGameInstance()->GetLocalPlayers())
    {
        const auto* Player = Cast<USportLocalPlayer>(Local);
        const int Slot = Local->GetIndexInGameInstance();
        if (Player && Player->bCouchActive && Slot >= 0 && Slot < 4) { Mask |= 1u << Slot; }
    }
    return Mask;
}

bool AArenaGameMode::HasMissingLocalPad() const
{
    for (const ULocalPlayer* Local : GetGameInstance()->GetLocalPlayers())
    {
        const auto* Player = Cast<USportLocalPlayer>(Local);
        if (Player && Player->bCouchActive && Player->bPadMissing) { return true; }
    }
    return false;
}

void AArenaGameMode::RefreshControllerPause()
{
    const bool Missing = HasMissingLocalPad();
    if (Missing && Phase == ELocalMatchPhase::Playing)
    {
        ToggleLocalPause();
        bPausedForController = true;
    }
    else if (!Missing && bPausedForController)
    {
        bPausedForController = false;
        if (Phase == ELocalMatchPhase::Paused) { ToggleLocalPause(); }
    }
}

void AArenaGameMode::LocalPadConnectionChanged(FInputDeviceId Device, bool Connected)
{
    if (!Device.IsValid() || GetNetMode() != NM_Standalone) { return; }
    for (ULocalPlayer* Local : GetGameInstance()->GetLocalPlayers())
    {
        auto* Player = Cast<USportLocalPlayer>(Local);
        if (Player && Player->MatchPad == Device) { Player->bPadMissing = !Connected; }
    }
    RefreshControllerPause();
}

bool AArenaGameMode::ObserveLocalPad(FPlatformUserId User, FInputDeviceId Device, bool StartPressed)
{
    if (!User.IsValid() || !Device.IsValid() || GetNetMode() != NM_Standalone) { return false; }
    UGameInstance* Game = GetGameInstance();
    auto* Assigned = Cast<USportLocalPlayer>(Game->FindLocalPlayerFromPlatformUserId(User));
    const bool JoiningLiveMatch = StartPressed && Phase != ELocalMatchPhase::Preparation && Phase != ELocalMatchPhase::Finished;
    if (Assigned && Assigned->bCouchActive && !Assigned->bSimulatedSeat && !Assigned->bPadMissing &&
        (Assigned->MatchPad == Device || (!Assigned->MatchPad.IsValid() && (!JoiningLiveMatch || !HasMissingLocalPad()))))
    {
        Assigned->MatchPad = Device;
        return false;
    }
    if (!JoiningLiveMatch) { return false; }

    USportLocalPlayer* Vacancy = nullptr;
    for (ULocalPlayer* Local : Game->GetLocalPlayers())
    {
        auto* Player = Cast<USportLocalPlayer>(Local);
        if (!Player) { continue; }
        if (Player->bCouchActive && Player->bPadMissing) { Vacancy = Player; break; }
        if (!Vacancy && (!Player->bCouchActive || Player->bSimulatedSeat)) { Vacancy = Player; }
    }
    if (!Vacancy && Game->GetNumLocalPlayers() < 4)
    {
        FString Error;
        Vacancy = Cast<USportLocalPlayer>(Game->CreateLocalPlayer(User, Error, true));
    }
    if (!Vacancy) { return false; }
    Vacancy->SetPlatformUserId(User);
    Vacancy->MatchPad = Device;
    Vacancy->bPadMissing = Vacancy->bSimulatedSeat = false;
    Vacancy->bCouchActive = true;
    bExhibition = false;
    AssignLocalSeats();
    RefreshControllerPause();
    return true;
}
