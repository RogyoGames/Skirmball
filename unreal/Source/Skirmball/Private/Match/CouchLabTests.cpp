#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER

#include "ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Presentation/ArenaHud.h"
#include "../Network/SportLocalPlayer.h"
#include "../Presentation/GamepadPrompts.h"
#include "CommonInputSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

namespace
{
AArenaGameMode* StandaloneArena()
{
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->GetNetMode() == NM_Standalone)
        {
            if (auto* Mode = Context.World()->GetAuthGameMode<AArenaGameMode>()) { return Mode; }
        }
    }
    return nullptr;
}

class FCheckCouchCapture final : public IAutomationLatentCommand
{
public:
    FCheckCouchCapture(FAutomationTestBase& InTest, AMatchController* InOwner, FString InPath, float InMatchTime = 0.f)
        : Test(InTest), Owner(InOwner), Path(MoveTemp(InPath)), Deadline(FPlatformTime::Seconds() + 45.), MatchTime(InMatchTime) {}

    virtual bool Update() override
    {
        if (!Requested && Owner.IsValid())
        {
            const auto* Hud = AArenaHud::SharedViewport(*Owner.Get());
            const auto* Game = Owner->GetWorld()->GetAuthGameMode<AArenaGameMode>();
            if (Hud && Hud->IsCourtReady() && Game && Game->GetMatch().ElapsedSeconds() >= MatchTime)
            {
                FScreenshotRequest::RequestScreenshot(Path, true, false);
                Requested = true;
            }
        }
        if (Requested && !FScreenshotRequest::IsScreenshotRequested() && IFileManager::Get().FileSize(*Path) > 0) { return true; }
        if (FPlatformTime::Seconds() < Deadline) { return false; }
        Test.AddError(TEXT("The packaged viewport did not save its couch panel screenshot"));
        return true;
    }
private:
    FAutomationTestBase& Test;
    TWeakObjectPtr<AMatchController> Owner;
    FString Path;
    double Deadline;
    float MatchTime;
    bool Requested = false;
};

// Replays the approved roster review's alternating shoulder presses on independent controller seats.
class FCheckRosterControls final : public IAutomationLatentCommand
{
public:
    FCheckRosterControls(FAutomationTestBase& InTest, AArenaGameMode* InMode, int InSeats, FName InFamily)
        : Test(InTest), Mode(InMode), Seats(InSeats), Family(InFamily), Deadline(FPlatformTime::Seconds() + 30.) {}

    bool Update() override
    {
        AArenaGameMode* Game = Mode.Get();
        if (!Game) { Test.AddError(TEXT("Roster world closed during controller input")); return true; }
        if (FPlatformTime::Seconds() > Deadline) { Test.AddError(TEXT("Match clock did not reach the roster input")); return true; }
        const float Time = Game->GetMatch().ElapsedSeconds();
        auto& Mapper = IPlatformInputDeviceMapper::Get();
        if (!Device.IsValid())
        {
            if (Time < 2.f * Slot) { return false; }
            Device = Mapper.AllocateNewInputDeviceId();
            const auto User = Slot == 0 ? Game->GetGameInstance()->GetFirstGamePlayer()->GetPlatformUserId() : Mapper.AllocateNewUserId();
            Game->ObserveLocalPad(User, Device, true);
            auto* Player = Cast<USportLocalPlayer>(Game->GetGameInstance()->FindLocalPlayerFromPlatformUserId(User));
            if (!Test.TestTrue(TEXT("Independent device owns its intended local seat"),
                Player && Player->MatchPad == Device && Player->GetIndexInGameInstance() == Slot)) { return true; }
            auto* Input = UCommonInputSubsystem::Get(Player);
            if (!Test.TestNotNull(TEXT("Local controller input subsystem"), Input)) { return true; }
            Input->SetGamepadInputType(Family);
            Input->SetCurrentInputType(ECommonInputType::Gamepad);
            if (!Test.TestTrue(TEXT("Seat uses controller prompts"), Input->GetCurrentInputType() == ECommonInputType::Gamepad)) { return true; }
            if (!Test.TestTrue(TEXT("HUD receives the configured controller family"),
                FGamepadPrompts::Family(Player) == (Family == TEXT("PlayStation") ? ESportGamepadFamily::PlayStation : ESportGamepadFamily::Xbox))) { return true; }
        }
        const auto* Player = Game->GetGameInstance()->GetLocalPlayers()[Slot];
        auto* Controller = CastChecked<AMatchController>(Player->PlayerController);
        const int Seat = Controller->GetSeat();
        if (!Test.TestEqual(TEXT("Controller owns its chosen team slot"), Seat, Game->Preparation().LocalSeat(Slot))) { return true; }
        const auto& Body = Game->GetMatch().Player(Seat);
        const auto& Kit = Body.Kit;
        const FKey Key = Slot % 2 == 0 ? EKeys::Gamepad_RightShoulder : EKeys::Gamepad_LeftShoulder;
        const float PressAt = 2.f * Slot + 1.18f;
        if (!Pressed && Time >= PressAt)
        {
            SelectionBefore = Kit.Selection();
            const bool Accepted = Controller->InputKey({Game->GetWorld()->GetGameViewport()->Viewport, Device, Key, IE_Pressed, FPlatformTime::Cycles64()});
            Test.AddInfo(FString::Printf(TEXT("J%d seat %d shoulder at %.3f, accepted %d, health %d, cooldown %.3f, selection %d"),
                Slot + 1, Seat, Time, Accepted, Body.Health, Body.SwitchCooldown, SelectionBefore));
            Pressed = true;
            return false;
        }
        if (!Pressed || Time < PressAt + .10f) { return false; }
        Controller->InputKey({Game->GetWorld()->GetGameViewport()->Viewport, Device, Key, IE_Released, FPlatformTime::Cycles64()});
        const int Expected = (SelectionBefore + (Slot % 2 == 0 ? 1 : Kit.Slots() - 1)) % Kit.Slots();
        if (!Test.TestEqual(FString::Printf(TEXT("J%d shoulder changes the referee's selected equipment"), Slot + 1),
            Kit.Selection(), Expected)) { return true; }
        ++Slot;
        Device = INPUTDEVICEID_NONE;
        Pressed = false;
        return Slot == Seats;
    }
private:
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaGameMode> Mode;
    int Seats;
    FName Family;
    double Deadline;
    int Slot = 0;
    int SelectionBefore = 0;
    FInputDeviceId Device = INPUTDEVICEID_NONE;
    bool Pressed = false;
};

class FCheckCouchReset final : public IAutomationLatentCommand
{
public:
    FCheckCouchReset(FAutomationTestBase& InTest, AArenaGameMode* InMode) : Test(InTest), Mode(InMode) {}
    virtual bool Update() override
    {
        if (!Mode.IsValid()) { Test.AddError(TEXT("Match ended before its return to preparation")); return true; }
        if (RecheckAt == 0.)
        {
            auto& Mapper = IPlatformInputDeviceMapper::Get();
            const auto Device = Mapper.AllocateNewInputDeviceId();
            const auto User = Mapper.AllocateNewUserId();
            Test.TestTrue(TEXT("A real device may take over a simulated seat"), Mode->ObserveLocalPad(User, Device, true));
            Mode->LocalPadConnectionChanged(Device, false);
            Mapper.Internal_MapInputDeviceToUser(Device, User, EInputDeviceConnectionState::Disconnected);
            Mode->ReturnToPreparation();
            RecheckAt = Mode->GetWorld()->GetTimeSeconds() + 1.;
            return false;
        }
        if (Mode->GetWorld()->GetTimeSeconds() < RecheckAt) { return false; }
        Test.TestEqual(TEXT("Preparation ignores disconnected devices and retired simulated players"), Mode->GetGameInstance()->GetNumLocalPlayers(), 1);
        Test.TestTrue(TEXT("The real seat remains active"), Mode->CouchSlotActive(0));
        return true;
    }
private:
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaGameMode> Mode;
    double RecheckAt = 0.;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballCouchLabTest, "Skirmball.Couch.Match",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballCouchLabTest::RunTest(const FString&)
{
    AArenaGameMode* Mode = StandaloneArena();
    if (!TestNotNull(TEXT("Standalone game world"), Mode)) { return false; }
    UGameInstance* Game = Mode->GetGameInstance();
    if (Mode->LocalPhase() != ELocalMatchPhase::Preparation || Game->GetNumLocalPlayers() != 1)
    {
        AddError(TEXT("Run this drill in a new single-seat packaged game with -NoGamepad"));
        return false;
    }
    auto* First = CastChecked<USportLocalPlayer>(Game->GetFirstGamePlayer());
    auto* Owner = CastChecked<AMatchController>(First->PlayerController);
    Mode->ChooseFormat(4);
    Mode->StartLocalRound(false);
    TestTrue(TEXT("Lab opens over live play"), Owner->ToggleCouchLab());
    Mode->AddCouchSeat();
    Mode->AddCouchSeat();
    Mode->AddCouchSeat();
    Mode->AddCouchSeat();
    TestEqual(TEXT("One physical and three simulated players"), Game->GetNumLocalPlayers(), 4);
    TestFalse(TEXT("Four-seat limit"), Mode->CanAddCouchSeat());
    const int Original = Mode->Preparation().LocalSeat(1);
    TestTrue(TEXT("Can choose the opposite team"), Mode->CanSwitchCouchTeam(1));
    Mode->SwitchCouchTeam(1);
    const int OpposingSeat = Mode->Preparation().LocalSeat(1);
    TestTrue(TEXT("Team changed"), OpposingSeat >= 4 && Original < 4);
    const auto Before = Mode->GetMatch().Player(OpposingSeat).Position;
    Mode->SetCouchDirection(1, {0, 1});
    for (int Step = 0; Step < 45; ++Step) { Mode->Tick(1.f / 120.f); }
    TestTrue(TEXT("Latched stick drives its own Challenger"), Mode->GetMatch().Player(OpposingSeat).Position.Y > Before.Y + .6f);
    Mode->StopCouchSeats();
    TestTrue(TEXT("Stop clears the latched stick"), Mode->CouchDirection(1).LengthSquared() == 0.f);
    Mode->GatherCouchSeats();
    Mode->Tick(1.f / 120.f);
    TestTrue(TEXT("Opponent follows the pilot"), Mode->CouchDirection(1).LengthSquared() > .5f);
    Mode->CycleCouchDriver();
    TestEqual(TEXT("Pilot advances to a simulated participant"), Mode->CouchDriver(), 1);
    TestEqual(TEXT("Mouse aim uses the piloted Challenger"), Mode->LocalControlSeat(*Owner), OpposingSeat);
    TestTrue(TEXT("Pilot may approach its locker"), Mode->CanApproachLocker());
    Mode->ApproachLocker();
    TestTrue(TEXT("Pilot reaches its own end of the field"), Mode->GetMatch().Player(OpposingSeat).Position.X > 20.f);
    Mode->ToggleCouchSeat(1);
    TestFalse(TEXT("Departure returns the athlete to its team AI"), Mode->CouchSlotActive(1));
    TestEqual(TEXT("Pilot returns to first player"), Mode->CouchDriver(), 0);
    Mode->ToggleCouchSeat(1);
    TestEqual(TEXT("Reconnect preserves team and number"), Mode->Preparation().LocalSeat(1), OpposingSeat);

    auto& Mapper = IPlatformInputDeviceMapper::Get();
    const auto Device = First->MatchPad.IsValid() ? First->MatchPad : Mapper.AllocateNewInputDeviceId();
    Mode->ObserveLocalPad(First->GetPlatformUserId(), Device, false);
    Mode->LocalPadConnectionChanged(Device, false);
    TestTrue(TEXT("Hardware loss pauses the match"), Mode->HasMissingLocalPad() && Mode->LocalPhase() == ELocalMatchPhase::Paused);
    Mode->ToggleLocalPause();
    TestTrue(TEXT("Missing pad keeps its reserved seat"), Mode->LocalPhase() == ELocalMatchPhase::Paused);
    const auto Replacement = Mapper.AllocateNewInputDeviceId();
    const auto NewUser = Mapper.AllocateNewUserId();
    TestTrue(TEXT("Start claims the missing seat"), Mode->ObserveLocalPad(NewUser, Replacement, true));
    TestEqual(TEXT("Replacement preserves the match seat"), Owner->GetSeat(), Mode->Preparation().LocalSeat(0));
    TestEqual(TEXT("The replacement did not create an extra player"), Game->GetNumLocalPlayers(), 4);
    TestTrue(TEXT("Play resumes on reconnection"), !Mode->HasMissingLocalPad() && Mode->LocalPhase() == ELocalMatchPhase::Playing);
    Mode->ToggleLocalPause();
    Mode->LocalPadConnectionChanged(Replacement, false);
    Mode->LocalPadConnectionChanged(Replacement, true);
    TestTrue(TEXT("A manual pause survives reconnection"), Mode->LocalPhase() == ELocalMatchPhase::Paused);
    Mode->ToggleLocalPause();

    FString Screenshot;
    if (FParse::Value(FCommandLine::Get(), TEXT("SkirmballCouchScreenshot="), Screenshot))
    {
        ADD_LATENT_AUTOMATION_COMMAND(FCheckCouchCapture(*this, Owner, Screenshot));
    }
    ADD_LATENT_AUTOMATION_COMMAND(FCheckCouchReset(*this, Mode));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballRosterTest, "Skirmball.Couch.Roster",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballRosterTest::RunTest(const FString&)
{
    auto* Mode = StandaloneArena();
    FString Path;
    if (!TestNotNull(TEXT("Standalone arena"), Mode) ||
        !TestTrue(TEXT("A roster capture path is required"), FParse::Value(FCommandLine::Get(), TEXT("SkirmballRosterScreenshot="), Path)))
    {
        return false;
    }
    const bool Four = FParse::Param(FCommandLine::Get(), TEXT("SkirmballFourSeats"));
    int32 Seats = Four ? 4 : 1;
    const bool TeamRoster = FParse::Value(FCommandLine::Get(), TEXT("SkirmballRosterSeats="), Seats);
    if (!TestTrue(TEXT("Supported local player count"), Seats >= 1 && Seats <= 4)) { return false; }
    Mode->ChooseFormat(Four || TeamRoster ? 4 : 2);
    if (TeamRoster)
    {
        // The approved solo-roster scene clears the fleet and sets all three AI groups inactive.
        Mode->Preparation().Fleet.Clear();
        Mode->Preparation().Levels.fill(Skirmball::EAiLevel::Inactive);
    }
    Mode->StartLocalRound(false);
    FString Family;
    const bool Gamepads = TeamRoster && FParse::Value(FCommandLine::Get(), TEXT("SkirmballRosterPad="), Family);
    if (Gamepads)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FCheckRosterControls(*this, Mode, Seats, FName(*Family)));
    }
    else
    {
        for (int I = 1; I < Seats; ++I) { Mode->AddCouchSeat(); }
        if (Four) { Mode->SwitchCouchTeam(1); }
        TestEqual(TEXT("Displayed local player count"), Mode->GetGameInstance()->GetNumLocalPlayers(), Seats);
    }
    auto* Owner = CastChecked<AMatchController>(Mode->GetWorld()->GetFirstPlayerController());
    // The reference roster capture hides its frame-time overlay; it covers the fourth player's marker.
    if (TeamRoster) { Owner->TogglePerformance(); }
    const float CaptureAt = Gamepads ? 2.f * (Seats - 1) + 1.30f : 0.f;
    ADD_LATENT_AUTOMATION_COMMAND(FCheckCouchCapture(*this, Owner, Path, CaptureAt));
    return true;
}
#endif
