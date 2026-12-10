#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
#include "CombatFieldDrawing.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatFieldSpriteTest, "Skirmball.Stadium.CombatSprites",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FCombatFieldSpriteTest::RunTest(const FString&)
{
    UWorld* World = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
    }
    auto* Toggle = IConsoleManager::Get().FindConsoleVariable(TEXT("Skirmball.BatchedCombat"));
    if (!TestNotNull(TEXT("Playable world"), World) || !TestNotNull(TEXT("Combat rendering option"), Toggle)) { return false; }
    ON_SCOPE_EXIT { Toggle->Unset(ECVF_SetByCode); };

    FCombatFieldDrawing Field;
    Field.Load();
    TArray<uint8> Pattern;
    UTexture2D* Atlases[2];
    for (int Page = 0; Page < 2; ++Page)
    {
        Pattern.Reset();
        for (int I = 0; I < 64; ++I)
        {
            Pattern.Append({uint8(40 + I * 3), uint8(215 - I * 3), uint8(35 + Page * 174), uint8(75 + I * 2)});
        }
        Atlases[Page] = UTexture2D::CreateTransient(8, 8, PF_R8G8B8A8, NAME_None, Pattern);
        if (!TestNotNull(TEXT("Test atlas"), Atlases[Page])) { return false; }
        Atlases[Page]->Filter = TF_Bilinear;
        Atlases[Page]->UpdateResource();
        Field.Register(Atlases[Page]);
    }
    constexpr int Width = 371, Height = 219;
    auto* Target = NewObject<UTextureRenderTarget2D>(World);
    Target->InitCustomFormat(Width, Height, PF_B8G8R8A8, true);
    Target->UpdateResourceImmediate(true);
    TArray<FColor> Control;
    for (bool Batched : {false, true})
    {
        Toggle->Set(int(Batched), ECVF_SetByCode);
        UKismetRenderingLibrary::ClearRenderTarget2D(World, Target, FLinearColor(.07f,.17f,.11f,.8f));
        FDrawToRenderTargetContext Context;
        UCanvas* Canvas = nullptr;
        FVector2D Surface;
        UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(World, Target, Canvas, Surface, Context);
        if (!TestNotNull(TEXT("Court canvas"), Canvas)) { return false; }
        auto View = Field.Project(*Canvas, FVector2D(184, 110), 4.45f);
        TestEqual(TEXT("Requested combat drawing path is active"), View.UsesBatchedSprites(), Batched);
        for (int I = 0; I < 30; ++I)
        {
            const FVector2D Corner((I % 6) * 55.25 - 10.5, (I / 6) * 43.125 - 6.25);
            const FLinearColor Ink(.25f + I % 4 * .2f, .34f, .76f - I % 3 * .19f, .23f + I % 5 * .18f);
            View.Sprite(Atlases[(I / 3) % 2], Corner, {83.5, 65.75}, {.1143,.086}, {.736,-.913},
                I % 3 ? (I * 27.5f) : 0.f, Ink);
        }
        UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(World, Context);
        TArray<FColor> Pixels;
        FReadSurfaceDataFlags Flags;
        Flags.SetLinearToGamma(false);
        if (!TestTrue(TEXT("Complete RGBA readback"), Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels, Flags)
            && Pixels.Num() == Width * Height)) { return false; }
        if (!Batched)
        {
            int Coverage = 0;
            for (const FColor Pixel : Pixels) { Coverage += Pixel != Pixels[0]; }
            TestTrue(TEXT("Clipped art and clear court exterior are both visible"), Coverage > 5000 && Coverage < Pixels.Num() - 1500);
            Control = MoveTemp(Pixels);
        }
        else
        {
            int Changed = 0, Peak = 0;
            for (int I = 0; I < Pixels.Num(); ++I)
            {
                Changed += Pixels[I] != Control[I];
                Peak = FMath::Max(Peak, FMath::Max3(FMath::Abs(Pixels[I].R-Control[I].R),
                    FMath::Abs(Pixels[I].G-Control[I].G), FMath::Abs(Pixels[I].B-Control[I].B)));
            }
            AddInfo(FString::Printf(TEXT("Compared %d RGBA pixels, maximum RGB byte difference %d"), Pixels.Num(), Peak));
            TestEqual(TEXT("Masked, rotated and overlapping combat art"), Changed, 0);
        }
    }
    return true;
}
#endif
