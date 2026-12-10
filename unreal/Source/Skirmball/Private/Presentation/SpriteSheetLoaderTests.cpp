#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
#include "SpriteSheetLoader.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballSheetLoaderTest, "Skirmball.Stadium.SpriteSheets",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballSheetLoaderTest::RunTest(const FString&)
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    TArray<FString> Paths;
    TArray<TObjectPtr<UTexture2D>> Sheets;
    Skirmball::LoadSpriteSheets(Paths, Sheets);
    if (!TestEqual(TEXT("An empty sheet set stays empty"), Sheets.Num(), 0)) { return false; }
    for (const TCHAR* Name : {TEXT("MovingHead.png"), TEXT("Ring.png"), TEXT("Soot.png"), TEXT("RescueHull.png"), TEXT("Minimap.png")}) { Paths.Add(Root / Name); }
    Skirmball::LoadSpriteSheets(Paths, Sheets);
    if (!TestEqual(TEXT("All clip indices are retained"), Sheets.Num(), Paths.Num())) { return false; }
    for (int I = 0; I < Paths.Num(); ++I)
    {
        auto* Serial = FImageUtils::ImportFileAsTexture2D(Paths[I]);
        if (!TestNotNull(TEXT("Reference texture"), Serial) || !TestNotNull(TEXT("Loaded texture"), Sheets[I].Get())) { return false; }
        auto* A = Serial->GetPlatformData();
        auto* B = Sheets[I]->GetPlatformData();
        if (!TestTrue(TEXT("Identical image dimensions, format, gamma and mip count"), A && B && A->SizeX == B->SizeX &&
            A->SizeY == B->SizeY && A->PixelFormat == B->PixelFormat && Serial->SRGB == Sheets[I]->SRGB && A->Mips.Num() == 1 && B->Mips.Num() == 1)) { return false; }
        auto& Original = A->Mips[0].BulkData;
        auto& Loaded = B->Mips[0].BulkData;
        if (!TestTrue(TEXT("Positive identical image byte count"), Original.GetBulkDataSize() > 0 && Original.GetBulkDataSize() == Loaded.GetBulkDataSize())) { return false; }
        const void* Left = Original.LockReadOnly();
        const void* Right = Loaded.LockReadOnly();
        const bool Same = Left && Right && FMemory::Memcmp(Left, Right, Original.GetBulkDataSize()) == 0;
        Loaded.Unlock();
        Original.Unlock();
        if (!TestTrue(*FString::Printf(TEXT("Every decoded texel at clip index %d matches serial import"), I), Same)) { return false; }
    }
    return true;
}
#endif
