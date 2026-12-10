#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "RenderingThread.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

namespace
{
class FCheckCourtBackground final : public IAutomationLatentCommand
{
public:
    FCheckCourtBackground(FAutomationTestBase& InTest, AArenaGameMode& Game, UGameViewportClient& Screen)
        : Test(InTest), Mode(&Game), Viewport(&Screen), Original(Screen.EngineShowFlags), Started(FPlatformTime::Seconds()) {
        FParse::Value(FCommandLine::Get(), TEXT("SkirmballBackgroundEvidence="), Evidence);
    }
    ~FCheckCourtBackground()
    {
        if (Capture.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(Capture); }
        if (Viewport.IsValid()) { Viewport->EngineShowFlags = Original; }
        if (Mode.IsValid() && Frozen) { UGameplayStatics::SetGamePaused(Mode.Get(), false); }
    }
    bool Update() override
    {
        const double Now = FPlatformTime::Seconds();
        if (!Mode.IsValid() || !Viewport.IsValid() || Now - Started > 45.)
        {
            Test.AddError(TEXT("Timed out comparing the background scene in the game viewport"));
            return true;
        }
        if (!Frozen)
        {
            if (Now - Started < 3.) { return false; }
            Frozen = UGameplayStatics::SetGamePaused(Mode.Get(), true);
            if (!Test.TestTrue(TEXT("Freeze an active local match for identical simulation samples"), Frozen)) { return true; }
            Capture = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FCheckCourtBackground::OnCapture);
            Next = Now + .6;
        }
        if (Now < Next) { return false; }
        // Render the variants on the same engine frame. A paused UWorld still supplies real frame deltas to Canvas.
        TGuardValue<float> Elapsed(Mode->GetWorld()->DeltaTimeSeconds, 0.f);
        TGuardValue<float> RealElapsed(Mode->GetWorld()->DeltaRealTimeSeconds, 0.f);
        FViewport* Surface = Viewport->Viewport;
        if (!Test.TestNotNull(TEXT("Viewport surface"), Surface)) { return true; }
        auto* ChallengerShader = IConsoleManager::Get().FindConsoleVariable(TEXT("Skirmball.BatchedChallengers"));
        auto* CourtShader = IConsoleManager::Get().FindConsoleVariable(TEXT("Skirmball.BatchedCourt"));
        auto* SurfaceShader = IConsoleManager::Get().FindConsoleVariable(TEXT("Skirmball.BatchedSurface"));
        if (!Test.TestNotNull(TEXT("Surface rendering configuration"), SurfaceShader) ||
            !Test.TestNotNull(TEXT("Challenger rendering configuration"), ChallengerShader) ||
            !Test.TestNotNull(TEXT("Court rendering configuration"), CourtShader)) { return true; }
        const FName ComparisonTag(TEXT("SkirmballBackgroundComparison"));
        ON_SCOPE_EXIT
        {
            ChallengerShader->Unset(ECVF_SetByCode, ComparisonTag);
            CourtShader->Unset(ECVF_SetByCode, ComparisonTag);
            SurfaceShader->Unset(ECVF_SetByCode, ComparisonTag);
        };
        const TCHAR* Comparisons[] = {TEXT("Frozen lit A/A control"), TEXT("Unlit background under authored court"),
            TEXT("Restored lit background"), TEXT("Batched illuminated players in the game viewport"),
            TEXT("Restored player material in the game viewport"), TEXT("Batched court and moving lights in the game viewport"),
            TEXT("All illuminated sprites in the game viewport"), TEXT("Restored materials for the complete court"),
            TEXT("Complete Canvas court with the 3D scene pass disabled"), TEXT("Restored 3D scene pass"),
            TEXT("Full-size sport surface with its circuit and wall maps"), TEXT("Restored sport surface material")};
        for (int Step = -2; Step <= int(UE_ARRAY_COUNT(Comparisons)); ++Step)
        {
            const bool Unlit = Step == 2 || Step >= 4;
            ChallengerShader->Set(Step == 4 || Step == 7 ? 1 : 0, ECVF_SetByCode, ComparisonTag);
            CourtShader->Set(Step == 6 || Step == 7 ? 1 : 0, ECVF_SetByCode, ComparisonTag);
            SurfaceShader->Set(Step == 11 ? 1 : 0, ECVF_SetByCode, ComparisonTag);
            Viewport->EngineShowFlags = FEngineShowFlags(ESFIM_Game);
            if (Unlit) { Viewport->EngineShowFlags.DisableFeaturesForUnlit(); }
            Viewport->EngineShowFlags.SetRendering(Step != 9);
            if (!Test.TestEqual(TEXT("Compare distinct background lighting modes"), bool(Viewport->EngineShowFlags.Lighting), !Unlit)) { return true; }
            Ready = false;
            FScreenshotRequest::RequestScreenshot(false);
            Surface->Draw(false);
            if (!Test.TestTrue(TEXT("Captured the same game frame"), Ready && Width >= 1920 && Height >= 1080 && Pixels.Num() == Width * Height)) { return true; }
            if (Step < 0) { continue; }
            if (!Evidence.IsEmpty())
            {
                TArray64<uint8> Encoded;
                FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Encoded);
                Test.TestTrue(TEXT("Saved background comparison image"), FFileHelper::SaveArrayToFile(Encoded, *(Evidence / FString::Printf(TEXT("background-%d.png"), Step))));
            }
            if (Step == 0)
            {
                int Coloured = 0;
                for (const auto& Pixel : Pixels) { Coloured += Pixel.R > 72 || Pixel.G > 82 || Pixel.B > 82; }
                if (!Test.TestTrue(TEXT("The actual court is drawn"), Coloured > Pixels.Num()/10)) { return true; }
                Reference = MoveTemp(Pixels);
                continue;
            }
            int Changed = 0, MaxRgbSum = 0, ChangedAlpha = 0;
            for (int I = 0; I < Pixels.Num(); ++I)
            {
                const FColor A = Pixels[I], B = Reference[I];
                if (A == B) { continue; }
                ++Changed;
                ChangedAlpha += A.A != B.A;
                MaxRgbSum = FMath::Max(MaxRgbSum, FMath::Abs(A.R-B.R) + FMath::Abs(A.G-B.G) + FMath::Abs(A.B-B.B));
            }
            Test.AddInfo(FString::Printf(TEXT("Background comparison %d: changed %d of %d pixels, max RGB sum %d, alpha changes %d"),
                Step, Changed, Pixels.Num(), MaxRgbSum, ChangedAlpha));
            if (Step == 11)
            {
                // Two independently compiled shaders illuminate the floor. Bound SDR rounding and its footprint.
                Test.TestTrue(Comparisons[Step - 1], MaxRgbSum <= 1 && Changed <= Pixels.Num() / 10000);
                Test.TestEqual(TEXT("Identical full-court coverage"), ChangedAlpha, 0);
            }
            else { Test.TestEqual(Comparisons[Step - 1], Changed, 0); }
        }
        FlushRenderingCommands();
        return true;
    }
private:
    void OnCapture(int32 InWidth, int32 InHeight, const TArray<FColor>& InPixels)
    {
        Width = InWidth; Height = InHeight; Pixels = InPixels; Ready = true;
    }
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaGameMode> Mode;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    FEngineShowFlags Original;
    FDelegateHandle Capture;
    double Started, Next = 0.;
    FString Evidence;
    int Width = 0, Height = 0;
    bool Frozen = false, Ready = false;
    TArray<FColor> Reference, Pixels;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballBackgroundTest, "Skirmball.Stadium.BackgroundScene",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballBackgroundTest::RunTest(const FString&)
{
    auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
    auto* World = Viewport ? Viewport->GetWorld() : nullptr;
    auto* Mode = World ? World->GetAuthGameMode<AArenaGameMode>() : nullptr;
    auto* Owner = World ? Cast<AMatchController>(World->GetFirstPlayerController()) : nullptr;
    if (!TestNotNull(TEXT("Local arena"), Mode) || !TestNotNull(TEXT("Viewport owner"), Owner)) { return false; }
    Mode->ChooseFormat(4);
    Mode->StartLocalRound(true);
    Owner->TogglePerformance();
    Owner->SyncLocalMenu();
    ADD_LATENT_AUTOMATION_COMMAND(FCheckCourtBackground(*this, *Mode, *Viewport));
    return true;
}
#endif
