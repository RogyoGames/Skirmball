#include "LocalCouchInputSubsystem.h"

#if !UE_SERVER
#include "ArenaGameMode.h"
#include "Async/Async.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"

namespace
{
class FLocalCouchInput final : public IInputProcessor
{
public:
    explicit FLocalCouchInput(UGameInstance* Game) : Instance(Game) {}

    virtual void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
    virtual const TCHAR* GetDebugName() const override { return TEXT("Skirmball couch input"); }

    virtual bool HandleKeyDownEvent(FSlateApplication& Slate, const FKeyEvent& Event) override
    {
        if (!Event.GetKey().IsGamepadKey() || Event.IsRepeat() || !Instance.IsValid()) { return false; }
        UWorld* World = Instance->GetWorld();
        if (!World || World->GetNetMode() != NM_Standalone) { return false; }
        UGameViewportClient* Viewport = Instance->GetGameViewportClient();
        if (!Viewport || !Viewport->GetGameViewportWidget().IsValid() ||
            Slate.FindWidgetWindow(Viewport->GetGameViewportWidget().ToSharedRef()) != Slate.GetActiveTopLevelWindow())
        {
            return false;
        }
        AArenaGameMode* Match = World->GetAuthGameMode<AArenaGameMode>();
        return Match && Match->ObserveLocalPad(Event.GetPlatformUserId(), Event.GetInputDeviceId(),
            Event.GetKey() == EKeys::Gamepad_Special_Right);
    }

private:
    TWeakObjectPtr<UGameInstance> Instance;
};
}
#endif

void ULocalCouchInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
#if !UE_SERVER
    if (FSlateApplication::IsInitialized() && !IsRunningDedicatedServer())
    {
        const TWeakObjectPtr<UGameInstance> Instance = GetGameInstance();
        ConnectionHandle = IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddLambda(
            [Instance](EInputDeviceConnectionState State, FPlatformUserId, FInputDeviceId Device)
            {
                AsyncTask(ENamedThreads::GameThread, [Instance, State, Device]
                {
                    if (!Instance.IsValid()) { return; }
                    UWorld* World = Instance->GetWorld();
                    if (!World || World->GetNetMode() != NM_Standalone) { return; }
                    if (auto* Match = World->GetAuthGameMode<AArenaGameMode>())
                    {
                        Match->LocalPadConnectionChanged(Device, State == EInputDeviceConnectionState::Connected);
                    }
                });
            });
        Listener = MakeShared<FLocalCouchInput>(GetGameInstance());
        FSlateApplication::Get().RegisterInputPreProcessor(Listener, EInputPreProcessorType::PreGame);
    }
#endif
}

void ULocalCouchInputSubsystem::Deinitialize()
{
#if !UE_SERVER
    if (ConnectionHandle.IsValid()) { IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(ConnectionHandle); }
    if (Listener && FSlateApplication::IsInitialized()) { FSlateApplication::Get().UnregisterInputPreProcessor(Listener); }
    Listener.Reset();
#endif
    Super::Deinitialize();
}
