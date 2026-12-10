#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
#include "ScannerBeam.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/AutomationTest.h"
#include "TextureResource.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballScannerBeamTest, "Skirmball.Stadium.ScannerBeam",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballScannerBeamTest::RunTest(const FString&)
{
    UWorld* World = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
    }
    if (!TestNotNull(TEXT("Playable world"), World)) { return false; }
    // A transparent upper row and fully painted lower row distinguish the lens and broad edge.
    const uint8 Pixels[] = {131,255,175,0, 131,255,175,0, 131,255,175,128, 131,255,175,128};
    auto* Ink = UTexture2D::CreateTransient(2, 2, PF_R8G8B8A8, NAME_None, MakeArrayView(Pixels));
    if (!TestNotNull(TEXT("Scan mask"), Ink)) { return false; }
    Ink->SRGB = true;
    Ink->NeverStream = true;
    Ink->UpdateResource();
    const FLinearColor Paint(FColor(131,255,175));
    for (bool Encoded : {false,true})
    {
        auto* Target = NewObject<UTextureRenderTarget2D>(World);
        Target->InitCustomFormat(48, 36, PF_B8G8R8A8, true);
        Target->TargetGamma = Encoded ? 2.2f : 1.f;
        Target->UpdateResourceImmediate(true);
        UKismetRenderingLibrary::ClearRenderTarget2D(World, Target, FLinearColor(.16f,.31f,.30f,.65f));
        FDrawToRenderTargetContext Context;
        FVector2D Extent;
        UCanvas* Canvas = nullptr;
        UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(World, Target, Canvas, Extent, Context);
        if (!TestNotNull(TEXT("Scan canvas"), Canvas)) { return false; }
        const Skirmball::FScannerBeam Beam{{18,3},{-4,31},{40,31},.65f};
        const bool Submitted = Skirmball::DrawScannerBeam(*Canvas, *Ink, Beam);
        UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(World, Context);
        if (!TestTrue(TEXT("Submitted scan"), Submitted)) { return false; }
        TArray<FColor> Surface;
        FReadSurfaceDataFlags Flags;
        Flags.SetLinearToGamma(false);
        if (!TestTrue(TEXT("Read scan"), Target->GameThread_GetRenderTargetResource()->ReadPixels(Surface, Flags)
            && Surface.Num() == 48 * 36)) { return false; }
        const FColor Background = Surface[35 * 48 + 47];
        const FLinearColor Light = Encoded ? FLinearColor(Background) : Background.ReinterpretAsLinear();
        for (const FIntPoint Sample : {FIntPoint(18,6), FIntPoint(18,17), FIntPoint(18,28)})
        {
            const float Tip = 1.f - (Sample.Y + .5f - 3.f) / 28.f;
            const float Alpha = FMath::Clamp(Tip * 2.f - .5f, 0.f, 1.f) * 128.f / 255.f * Beam.Opacity;
            FLinearColor Expected = FMath::Lerp(Light, Paint, Alpha);
            Expected.A = Alpha + (1.f - Alpha) * (Background.A / 255.f);
            const FColor RGB = Expected.ToFColor(Encoded);
            const FColor Actual = Surface[Sample.Y * 48 + Sample.X];
            const int Error = FMath::Max3(FMath::Abs(RGB.R-Actual.R), FMath::Abs(RGB.G-Actual.G), FMath::Abs(RGB.B-Actual.B));
            TestTrue(FString::Printf(TEXT("Surface gamma %g y=%d expected %s, read %s"), Target->TargetGamma,
                Sample.Y, *RGB.ToString(), *Actual.ToString()), Error <= 1 && FMath::Abs(RGB.A-Actual.A) <= 1);
        }
        TestEqual(TEXT("Uncovered pixel inside bounding rectangle"), Surface[5 * 48 + 1], Background);
    }
    return true;
}
#endif
