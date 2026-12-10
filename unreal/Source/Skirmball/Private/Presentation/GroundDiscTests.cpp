#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
#include "GroundDiscs.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/AutomationTest.h"
#include "TextureResource.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballGroundDiscTest, "Skirmball.Stadium.GroundDiscs",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballGroundDiscTest::RunTest(const FString&)
{
    UWorld* World = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
    }
    if (!TestNotNull(TEXT("Playable world"), World)) { return false; }
    const uint8 WhiteHalf[] = {255, 255, 255, 128};
    auto* Mask = UTexture2D::CreateTransient(1, 1, PF_R8G8B8A8, NAME_None, MakeArrayView(WhiteHalf));
    if (!TestNotNull(TEXT("Translucent test mask"), Mask)) { return false; }
    auto* Target = NewObject<UTextureRenderTarget2D>(World);
    const FLinearColor Red(.79f,.025f,.03f,.63f), Gold(.88f,.51f,.01f,.87f);
    const Skirmball::FGroundDisc Discs[] = {{{3, 10}, 20.f, Red}, {{16, 10}, 20.f, Gold}, {{400, 10}, 12.f, Red}};
    for (bool Encoded : {false,true})
    {
        Target->InitCustomFormat(42, 30, PF_B8G8R8A8, true);
        Target->TargetGamma = Encoded ? 2.2f : 1.f;
        Target->UpdateResourceImmediate(true);
        UKismetRenderingLibrary::ClearRenderTarget2D(World, Target, FLinearColor(.19f,.43f,.39f,.68f));
        FDrawToRenderTargetContext Context;
        FVector2D Surface;
        UCanvas* Canvas = nullptr;
        UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(World, Target, Canvas, Surface, Context);
        if (!TestNotNull(TEXT("Marker canvas"), Canvas)) { return false; }
        if (!TestTrue(TEXT("Submitted marker layer"), Skirmball::DrawGroundDiscs(*Canvas, *Mask, Discs))) { return false; }
        FCanvasTileItem Above(FVector2D(8, 8), FVector2D(4,4), FLinearColor::White);
        Above.BlendMode = SE_BLEND_Opaque;
        Canvas->DrawItem(Above);
        UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(World, Context);
        TArray<FColor> Pixels;
        FReadSurfaceDataFlags Flags;
        Flags.SetLinearToGamma(false);
        if (!TestTrue(TEXT("Read composed surface"), Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels, Flags)
            && Pixels.Num() == 42 * 30)) { return false; }
        const FColor Backdrop = Pixels[28 * 42 + 40];
        const FLinearColor Light = Encoded ? FLinearColor(Backdrop) : Backdrop.ReinterpretAsLinear();
        const auto Verify = [&](int X, int Y, bool First, bool Second)
        {
            FLinearColor Expected = Light;
            if (First) { Expected = FMath::Lerp(Expected, Red, Red.A * 128.f / 255.f); }
            if (Second) { Expected = FMath::Lerp(Expected, Gold, Gold.A * 128.f / 255.f); }
            const FColor RGB = Expected.ToFColor(Encoded);
            const FColor Actual = Pixels[Y * 42 + X];
            const int Error = FMath::Max3(FMath::Abs(RGB.R-Actual.R), FMath::Abs(RGB.G-Actual.G), FMath::Abs(RGB.B-Actual.B));
            TestTrue(FString::Printf(TEXT("Surface gamma %g pixel (%d,%d), expected RGB %s, read %s"),
                Target->TargetGamma, X, Y, *RGB.ToString(), *Actual.ToString()), Error <= 1 && Actual.A == Backdrop.A);
        };
        Verify(0, 10, true, false);
        Verify(9, 4, true, true);
        Verify(18, 10, false, true);
        Verify(41, 10, false, false);
        TestEqual(TEXT("Foreground sprite occludes both markers"), Pixels[9 * 42 + 9], FColor::White);
    }
    return true;
}
#endif
