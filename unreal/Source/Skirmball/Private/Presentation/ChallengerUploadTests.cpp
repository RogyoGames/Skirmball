#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS && !UE_BUILD_SHIPPING && !UE_SERVER
#include "ChallengerDrawing.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformProcess.h"
#include "Misc/AutomationTest.h"
#include "RHIGPUReadback.h"
#include "RHICommandList.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
bool MatchesGpuTexture(UTexture2D& Texture, const TArray<uint8>& Expected, int32 Side)
{
    bool Matches = false;
    FTextureResource* Resource = Texture.GetResource();
    ENQUEUE_RENDER_COMMAND(CheckChallengerPixels)([Resource, &Expected, &Matches, Side](FRHICommandListImmediate& Commands)
    {
        FRHIGPUTextureReadback Readback(TEXT("SkirmballChallengerUpload"));
        Readback.EnqueueCopy(Commands, Resource->TextureRHI, FIntVector::ZeroValue, 0, FIntVector(Side, Side, 1));
        Commands.BlockUntilGPUIdle();
        int32 Pitch = 0;
        const auto* Pixels = static_cast<const uint8*>(Readback.Lock(Pitch));
        if (Pixels && Pitch >= Side)
        {
            Matches = true;
            for (int32 Row = 0; Row < Side && Matches; ++Row)
            {
                Matches = FMemory::Memcmp(Pixels + Row * Pitch * 4, Expected.GetData() + Row * Side * 4, Side * 4) == 0;
            }
        }
        if (Pixels) { Readback.Unlock(); }
    });
    FlushRenderingCommands();
    return Matches;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChallengerUploadTest, "Skirmball.Stadium.ChallengerUpload",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FChallengerUploadTest::RunTest(const FString&)
{
    constexpr int32 Side = FChallengerDrawing::Side;
    FChallengerDrawing Drawing;
    TStrongObjectPtr<UTexture2D> Texture(UTexture2D::CreateTransient(Side, Side, PF_R8G8B8A8));
    Texture->NeverStream = true;
    Texture->UpdateResource();
    FlushRenderingCommands();
    Skirmball::FChallengerSockets Sockets;
    int32 RegionsChecked = 0;
    bool WasCompact = false;
    for (int32 Step = 0; Step < 130; ++Step)
    {
        float Inputs[32]{};
        Inputs[0] = Step / 120.f;
        Inputs[1] = (Step % 60) * .06f;
        Inputs[3] = .8f;
        Inputs[5] = Inputs[7] = Inputs[25] = 1.f;
        Inputs[9] = float(Step / 24 % 10);
        Inputs[10] = float(Step / 60 % 2);
        Inputs[13] = Inputs[17] = 2.f;
        Inputs[27] = 3.f;
        if (Step % 60 < 10)
        {
            Inputs[15] = Inputs[21] = 1.f;
            Inputs[17] = (Step % 60) / 120.f;
            Inputs[29] = Inputs[1] + 3.2f;
            Inputs[30] = -1.3f;
        }
        const double Deadline = FPlatformTime::Seconds() + 5.;
        while (!Drawing.Queue(0, Inputs) && !Drawing.HasFailed() && FPlatformTime::Seconds() < Deadline) { FPlatformProcess::Sleep(.001f); }
        while (Drawing.PaintedSeconds(0) != Inputs[0] && !Drawing.HasFailed() && FPlatformTime::Seconds() < Deadline)
        {
            Drawing.Present(0, *Texture, Sockets);
            FPlatformProcess::Sleep(.001f);
        }
        float Painted = -1.f;
        const auto* Pixels = Drawing.UploadedPixels(0, Painted);
        if (!TestTrue(FString::Printf(TEXT("Pose %d (%.8f) reached upload; last %.8f, status %d, failed %d"),
            Step, Inputs[0], Painted, Drawing.UploadStatus(0), Drawing.HasFailed()), Pixels && Painted == Inputs[0])) { return false; }
        // This synchronous fixture owns the game thread. Drain the upload submitted on this synthetic frame.
        FlushRenderingCommands();
        const bool Compact = Drawing.TransparentUVInset(0) > 0.f;
        if (Step == 0 || Compact != WasCompact || Step == 129)
        {
            if (!TestTrue(FString::Printf(TEXT("Every GPU texel agrees at step %d"), Step), MatchesGpuTexture(*Texture, *Pixels, Side))) { return false; }
            ++RegionsChecked;
        }
        WasCompact = Compact;
    }
    return TestTrue(TEXT("The GPU check included both expanding and shrinking uploads"), RegionsChecked >= 5);
}
#endif
