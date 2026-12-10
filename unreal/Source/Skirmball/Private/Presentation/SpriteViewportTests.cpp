#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
#include "SpriteViewport.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "TextureResource.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballSpriteViewportTest, "Skirmball.Stadium.SpriteVisibility",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballSpriteViewportTest::RunTest(const FString&)
{
    const FVector2D View(1920, 1080), Size(120, 280), Centre(.5, .5);
    TestFalse(TEXT("Far gate outside viewport"), Skirmball::SpriteIntersectsViewport(View, {-525,-500}, Size, Centre, 61.f));
    TestTrue(TEXT("A sprite covering the viewport can have all four corners outside"), Skirmball::SpriteIntersectsViewport(
        View, {-300,-400}, {2700,2300}, Centre, 37.f));
    TestTrue(TEXT("Subpixel border is retained"), Skirmball::SpriteIntersectsViewport(View, {1920.5, 490}, Size, Centre, 0));
    TestFalse(TEXT("Fully outside axis-aligned sprite"), Skirmball::SpriteIntersectsViewport(View, {1922, 490}, Size, Centre, 0));
    TestTrue(TEXT("Mirrored extent crossing the right edge"), Skirmball::SpriteIntersectsViewport(View, {1950, 490}, {-120,280}, Centre, 0));

    const FVector2D Pivots[] = {Centre, {0,0}, {.5,86./130.}, {.5,0}, {1,1}};
    const FVector2D Corners[] = {{-110,-200},{1840,-110},{1820,830},{-100,880}};
    int Touching = 0;
    for (const auto& Pivot : Pivots)
    for (const auto& Corner : Corners)
    for (int Angle = 0; Angle < 360; Angle += 5)
    {
        const auto Anchor = Corner + Size * Pivot;
        const bool Kept = Skirmball::SpriteIntersectsViewport(View, Corner, Size, Pivot, float(Angle));
        for (int X = 0; X <= 4; ++X)
        for (int Y = 0; Y <= 4; ++Y)
        {
            const auto At = Anchor + ((FVector2D(X*.25,Y*.25) - Pivot) * Size).GetRotated(Angle);
            if (At.X >= 0 && At.Y >= 0 && At.X < View.X && At.Y < View.Y)
            {
                ++Touching;
                if (!Kept) { AddError(TEXT("A rotated gate or effect intersected the viewport and was culled")); return false; }
            }
        }
    }
    TestTrue(TEXT("Exercised visible samples near all four corners"), Touching > 1000);

    UWorld* World = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
    }
    auto* Ink = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
    if (!TestNotNull(TEXT("Viewport world"), World) || !TestNotNull(TEXT("Test texture"), Ink)) { return false; }
    auto* Target = UKismetRenderingLibrary::CreateRenderTarget2D(World, 257, 193, RTF_RGBA8);
    if (!TestNotNull(TEXT("Raster comparison surface"), Target)) { return false; }
    TArray<FColor> Reference;
    for (const bool Cull : {false, true})
    {
        UKismetRenderingLibrary::ClearRenderTarget2D(World, Target, FLinearColor::Black);
        FDrawToRenderTargetContext Context;
        UCanvas* Canvas = nullptr;
        FVector2D TargetSize;
        UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(World, Target, Canvas, TargetSize, Context);
        if (!TestNotNull(TEXT("Raster comparison canvas"), Canvas)) { return false; }
        FRandomStream Sequence(38921);
        int Submitted = 0;
        for (int I = 0; I < 256; ++I)
        {
            const float X = Sequence.FRandRange(-260.f, 510.f);
            const float Y = Sequence.FRandRange(-230.f, 405.f);
            const float W = Sequence.FRandRange(10.f, 145.f);
            const float H = Sequence.FRandRange(9.f, 135.f);
            const float Yaw = (I & 1) ? Sequence.FRandRange(-180.f,180.f) : 0.f;
            const auto Pivot = Pivots[I % UE_ARRAY_COUNT(Pivots)];
            const auto Tint = FLinearColor(float((I % 3) == 0), float((I % 3) == 1), float((I % 3) == 2), .73f);
            if (!Cull || Skirmball::SpriteIntersectsViewport(TargetSize, {X,Y}, {W,H}, Pivot, Yaw))
            {
                ++Submitted;
                Canvas->K2_DrawTexture(Ink, {X,Y}, {W,H}, {0,0}, {1,1}, Tint, BLEND_Translucent, Yaw, Pivot);
            }
        }
        UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(World, Context);
        TArray<FColor> Pixels;
        if (!TestTrue(TEXT("Read comparison pixels"), Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels)) ||
            !TestEqual(TEXT("Complete viewport surface"), Pixels.Num(), 257 * 193)) { return false; }
        if (Cull)
        {
            TestTrue(TEXT("Offscreen work discarded"), Submitted < 200);
            TestTrue(TEXT("All edge, hinge and layering pixels preserved"), Pixels == Reference);
        }
        else
        {
            if (!TestTrue(TEXT("Test image contains coloured sprites"), Pixels.ContainsByPredicate(
                [](FColor P) { return P.R > 50 || P.G > 50 || P.B > 50; }))) { return false; }
            Reference = MoveTemp(Pixels);
        }
    }
    return true;
}
#endif
