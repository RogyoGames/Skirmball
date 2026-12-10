#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER

#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

namespace
{
class FCheckMatchResultScreen final : public IAutomationLatentCommand
{
public:
    FCheckMatchResultScreen(FAutomationTestBase& InTest, AArenaGameMode* InMode, FString InPath)
        : Test(InTest), Mode(InMode), Path(MoveTemp(InPath)), Deadline(FPlatformTime::Seconds() + 40.) {}

    bool Update() override
    {
        if (!Mode.IsValid() || FPlatformTime::Seconds() >= Deadline)
        {
            Test.AddError(TEXT("The finished match did not show and capture its result card with keyboard focus"));
            return true;
        }
        auto& Slate = FSlateApplication::Get();
        const auto Focus = Slate.GetUserFocusedWidget(0);
        if (!Focus || Focus->GetType() != FName(TEXT("SMatchResultPanel")) ||
            Focus->GetCachedGeometry().GetLocalSize().X <= 0.f) { return false; }
        if (!Requested)
        {
            FScreenshotRequest::RequestScreenshot(Path, true, false);
            Requested = true;
            return false;
        }
        if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*Path) <= 0) { return false; }
        const FKeyEvent Confirm(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
        Test.TestTrue(TEXT("The focused results card handles Enter"), Slate.ProcessKeyDownEvent(Confirm));
        Test.TestTrue(TEXT("Replay returns to match preparation"), Mode->LocalPhase() == ELocalMatchPhase::Preparation);
        return true;
    }
private:
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaGameMode> Mode;
    FString Path;
    double Deadline;
    bool Requested = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballMatchResultTest, "Skirmball.Couch.Results",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballMatchResultTest::RunTest(const FString&)
{
    AArenaGameMode* Mode = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->GetNetMode() == NM_Standalone)
        {
            Mode = Context.World()->GetAuthGameMode<AArenaGameMode>();
            if (Mode) { break; }
        }
    }
    FString Path;
    if (!TestNotNull(TEXT("Standalone world"), Mode) ||
        !TestTrue(TEXT("An explicit result capture path is required"), FParse::Value(FCommandLine::Get(), TEXT("SkirmballResultScreenshot="), Path)))
    {
        return false;
    }
    Mode->ChooseFormat(2);
    Mode->StartLocalRound(false);
    for (int Second = 0; Second < 900 && Mode->LocalPhase() == ELocalMatchPhase::Playing; ++Second)
    {
        Mode->Tick(1.f);
    }
    if (!TestTrue(TEXT("Full time after a 2v2 with a local seat"), Mode->LocalPhase() == ELocalMatchPhase::Finished)) { return false; }
    const auto* State = Mode->GetGameState<AMatchState>();
    if (!TestNotNull(TEXT("Published scores"), State)) { return false; }
    TestEqual(TEXT("One result row per Challenger"), State->GetFrame().Results.Num(), 4);
    auto* Controller = Cast<AMatchController>(Mode->GetWorld()->GetFirstPlayerController());
    if (!TestNotNull(TEXT("Local results controller"), Controller)) { return false; }
    Controller->TogglePerformance();
    Controller->SyncLocalMenu();
    ADD_LATENT_AUTOMATION_COMMAND(FCheckMatchResultScreen(*this, Mode, Path));
    return true;
}
#endif
