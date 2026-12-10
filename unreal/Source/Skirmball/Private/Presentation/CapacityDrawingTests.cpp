#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS && !UE_BUILD_SHIPPING && !UE_SERVER
#include "ChallengerDrawing.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformProcess.h"
#include "Misc/AutomationTest.h"
#include "RenderingThread.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCapacityDrawingTest, "Skirmball.Stadium.CapacityRaster",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FCapacityDrawingTest::RunTest(const FString&)
{
    constexpr int Sizes[] = {150, 156, 90};
    for (int Kind = 0; Kind < UE_ARRAY_COUNT(Sizes); ++Kind)
    {
        const int Side = Sizes[Kind];
        FChallengerDrawing Cached(TEXT("ChallengerEffects.txt"), Side, 48.f);
        FChallengerDrawing Original(TEXT("ChallengerEffects.txt"), Side, 48.f);
        TStrongObjectPtr<UTexture2D> A(UTexture2D::CreateTransient(Side, Side, PF_R8G8B8A8));
        TStrongObjectPtr<UTexture2D> B(UTexture2D::CreateTransient(Side, Side, PF_R8G8B8A8));
        A->UpdateResource();
        B->UpdateResource();
        float Inputs[32] {};
        Inputs[1] = float(Kind);
        for (int Stage = 1; Stage <= 5; ++Stage)
        {
            Inputs[0] = float(Stage);
            // Stage two advances only the clock. Stage four combines a deflection and a new bearing.
            if (Stage != 2)
            {
                Inputs[2] = Stage == 5 ? .02f : .45f + .08f * Stage;
                Inputs[3] = Stage == 4 ? .8f : 0.f;
                Inputs[4] = Inputs[7] = Inputs[8] = .7f * Stage;
                Inputs[5] = .15f * Stage;
                Inputs[6] = Stage == 4 ? 1.f : 0.f;
            }
            const float ExpectedCached = Stage == 2 ? 1.f : float(Stage);
    Skirmball::FChallengerSockets Socket;
            const double Deadline = FPlatformTime::Seconds() + 4.;
            do
            {
                Cached.DrawEffect(0, Inputs, *A);
                if (Original.Queue(0, Inputs)) { Original.Present(0, *B, Socket); }
                if (Cached.PaintedSeconds(0) == ExpectedCached && Original.PaintedSeconds(0) == float(Stage)) { break; }
                FlushRenderingCommands();
                FPlatformProcess::SleepNoStats(.001f);
            } while (FPlatformTime::Seconds() < Deadline);
            float CachedTime, OriginalTime;
            const auto* CachedPixels = Cached.UploadedPixels(0, CachedTime);
            const auto* OriginalPixels = Original.UploadedPixels(0, OriginalTime);
            const FString Label = FString::Printf(TEXT("Effect %d stage %d"), Kind, Stage);
            if (!TestEqual(Label + TEXT(" cached confirmation"), CachedTime, ExpectedCached) ||
                !TestEqual(Label + TEXT(" original confirmation"), OriginalTime, float(Stage)) ||
                !TestTrue(Label + TEXT(" complete RGBA tiles"), CachedPixels && OriginalPixels &&
                    CachedPixels->Num() == Side * Side * 4 && *CachedPixels == *OriginalPixels)) { return false; }
        }
        FlushRenderingCommands();
    }
    return true;
}
#endif
