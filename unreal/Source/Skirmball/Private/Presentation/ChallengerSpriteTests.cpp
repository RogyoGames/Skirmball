#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
#include "StadiumSprite.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "TextureResource.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballLitSpriteTest, "Skirmball.Stadium.ChallengerSprite",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballLitSpriteTest::RunTest(const FString&)
{
    UWorld* World = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
    }
    if (!TestNotNull(TEXT("Playable world"), World)) { return false; }
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    auto* Art = FImageUtils::ImportFileAsTexture2D(Root / TEXT("RescueHull.png"));
    auto* Markings = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Markings.png"));
    auto* Head = FImageUtils::ImportFileAsTexture2D(Root / TEXT("MovingHead.png"));
    auto* Lamps = FImageUtils::ImportFileAsTexture2D(Root / TEXT("RobotLenses.png"));
    auto* Boundary = FImageUtils::ImportFileAsTexture2D(Root / TEXT("BoundaryResponse.png"));
    auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/StadiumMaterials/M_StadiumLook.M_StadiumLook"));
    auto* Floor = LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/Court.Court"));
    const Skirmball::FStadiumSurfaceMaps SurfaceMaps{
        LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/LightCircuits.LightCircuits")),
        LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/WallFixtures.WallFixtures"))};
    if (!TestNotNull(TEXT("Authored floor"), Floor) || !TestNotNull(TEXT("Circuit map"), SurfaceMaps.Circuits) ||
        !TestNotNull(TEXT("Venue fixtures"), SurfaceMaps.Fixtures)) { return false; }
    TArray<uint8> Mask;
    if (!TestNotNull(TEXT("Sprite with translucent edges"), Art) || !TestNotNull(TEXT("Reference material"), Base) ||
        !TestNotNull(TEXT("Court markings"), Markings) || !TestNotNull(TEXT("Moving lamp"), Head) ||
        !TestNotNull(TEXT("Robot approach lamps"), Lamps) || !TestNotNull(TEXT("Boundary mask"), Boundary) ||
        !TestTrue(TEXT("Stadium circuits"), FFileHelper::LoadFileToArray(Mask, *(Root / TEXT("StadiumField.bytes"))) &&
            Mask.Num() == 912 * 588 * 4)) { return false; }
    auto* Field = UTexture2D::CreateTransient(912, 588, PF_R8G8B8A8, NAME_None, Mask);
    TArray<FLinearColor> Desk;
    Desk.Init(FLinearColor::Transparent, 131);
    Desk[129] = FLinearColor(.71f,.22f,.33f,-1.f);
    Desk[130] = FLinearColor(38.f,6.f,0.f,0.f);
    Desk[0] = FLinearColor(.32f,.85f,.49f,.81f);
    Desk[7] = FLinearColor(.8f, .4f, .7f, 1.f);
    Desk[11] = FLinearColor(.91f,.65f,.2f,.9f);
    Desk[19] = FLinearColor(.65f,.14f,.83f,0.f);
    Desk[14] = FLinearColor(-12.f,2.f,8.f,10.f);
    Desk[15] = FLinearColor(.9f,.2f,.3f,.8f);
    Desk[16] = FLinearColor(14.f,1.f,12.f,7.f);
    Desk[17] = FLinearColor(.41f,.59f,1.f,.7f);
    const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Desk.GetData()), Desk.Num()*sizeof(FLinearColor));
    auto* Cues = UTexture2D::CreateTransient(Desk.Num(), 1, PF_A32B32G32R32F, NAME_None, Bytes);
    if (!TestNotNull(TEXT("Field texture"), Field) || !TestNotNull(TEXT("Cue texture"), Cues)) { return false; }
    for (UTexture2D* Texture : {Field, Cues})
    {
        Texture->SRGB = false;
        Texture->Filter = TF_Nearest;
        Texture->AddressX = Texture->AddressY = TA_Clamp;
        Texture->UpdateResource();
    }

    Lamps->SRGB = false;
    Lamps->Filter = TF_Bilinear;
    Lamps->AddressX = Lamps->AddressY = TA_Clamp;
    Lamps->UpdateResource();
    Markings->SRGB = false;
    Markings->UpdateResource();
    Boundary->SRGB = false;
    Boundary->Filter = TF_Bilinear;
    Boundary->UpdateResource();
    auto* Target = NewObject<UTextureRenderTarget2D>(World);
    Target->InitCustomFormat(511, 913, PF_B8G8R8A8, true);
    Target->UpdateResourceImmediate(true);
    const FLinearColor Clear(.12f,.29f,.19f,.65f);
    TArray<FColor> Control;
    for (bool Batched : {false,true})
    {
        UKismetRenderingLibrary::ClearRenderTarget2D(World, Target, Clear);
        FDrawToRenderTargetContext Context;
        UCanvas* Canvas = nullptr;
        FVector2D Surface;
        UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(World, Target, Canvas, Surface, Context);
        if (!TestNotNull(TEXT("Comparison canvas"), Canvas)) { return false; }
        constexpr int Modes[] = {1, 6, 7, 0, 2, 3, 4, 11, 10};
        UTexture2D* const Tiles[] = {Art, Art, Art, Art, Markings, Head, Head, Lamps, Floor};
        for (int I = 0; I < 6 * int(UE_ARRAY_COUNT(Modes)); ++I)
        {
            // The camera projects double coordinates. Rounding the far edge before the extent changes this tile.
            const bool FractionalPose = I < 18 || Modes[I / 6] == 3 || Modes[I / 6] == 4;
            const FVector2D Corner = FVector2D((I % 6) * 90.5 - 18.25, (I / 6) * 99.25 - 10.5) +
                (FractionalPose ? FVector2D(.013347, .317156) : FVector2D::ZeroVector);
            const double Width = 84. + I % 4 * 13.25 + (FractionalPose ? .0123 : 0.);
            const int Mode = Modes[I / 6];
            const bool Flip = I < 18;
            // Exercise a compact Challenger alongside a full-size extended pose.
            const float UVInset = Flip && I % 2 ? 555.f / 2048.f : 0.f;
            const float UVSpan = 1.f - 2.f * UVInset;
            const float Yaw = Mode == 3 || Mode == 4 || Mode == 11 ? I * 13.5f : 0.f;
            const FVector2D Size(Width, Flip ? Width : Width * .82f);
            UTexture2D* Tile = Tiles[I / 6];
            const Skirmball::FStadiumSpriteLighting Light {
                Mode == 10 ? FLinearColor(-50.67f,32.67f,101.33f,-65.33f) : FLinearColor((I%6-3)*6.f,-4.f,3.33f,3.33f),
                Mode == 11 ? FLinearColor(float(I%4), .48f + float(I%3)*.51f, 0, 0) :
                    FLinearColor(.3f, float(I%5)*.24f, float(I%2), float((I/2)%2)),
                FLinearColor(.8f,.6f,.2f,1.f),
                float(Mode), 5.f
            };
            if (Batched)
            {
                TestTrue(TEXT("Submitted the illuminated sprite"), Skirmball::DrawStadiumSprite(*Canvas, *Tile, *Cues, *Field,
                    Boundary, Corner, Size, Light, Flip, Yaw, UVInset, Mode == 10 ? &SurfaceMaps : nullptr));
            }
            else
            {
                auto* Material = UMaterialInstanceDynamic::Create(Base, World);
                Material->SetTextureParameterValue(TEXT("Art"), Tile);
                Material->SetTextureParameterValue(TEXT("Boundary"), Boundary);
                Material->SetScalarParameterValue(TEXT("CentreRadius"), Light.CentreRadius);
                Material->SetTextureParameterValue(TEXT("Stage"), Cues);
                Material->SetTextureParameterValue(TEXT("Field"), Field);
                if (Mode == 10)
                {
                    Material->SetTextureParameterValue(TEXT("Circuits"), SurfaceMaps.Circuits);
                    Material->SetTextureParameterValue(TEXT("Fixtures"), SurfaceMaps.Fixtures);
                }
                Material->SetScalarParameterValue(TEXT("Mode"), Light.Mode);
                Material->SetVectorParameterValue(TEXT("Rect"), Light.WorldRect);
                Material->SetVectorParameterValue(TEXT("CueData"), Light.CueData);
                Material->SetVectorParameterValue(TEXT("TeamColor"), Light.TeamColor);
                Canvas->K2_DrawMaterial(Material, Corner, Size, {UVInset, Flip ? 1.f - UVInset : UVInset},
                    {UVSpan, Flip ? -UVSpan : UVSpan}, Yaw, {.5, .5});
            }
        }
        UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(World, Context);
        TArray<FColor> Pixels;
        FReadSurfaceDataFlags Flags;
        Flags.SetLinearToGamma(false);
        if (!TestTrue(TEXT("Read full RGBA surface"), Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels, Flags) &&
            Pixels.Num() == Target->SizeX * Target->SizeY)) { return false; }
        if (!Batched)
        {
            const FColor Background = Pixels.Last();
            int Painted = 0;
            for (const FColor& Pixel : Pixels) { Painted += Pixel != Background; }
            if (!TestTrue(TEXT("Substantial visible sprite coverage"), Painted > 5000 && Painted < Pixels.Num())) { return false; }
            Control = MoveTemp(Pixels);
        }
        else
        {
            int RgbDifferences = 0, AlphaDifferences = 0, MaxRgb = 0;
            for (int I = 0; I < Pixels.Num(); ++I)
            {
                const FColor A = Control[I], B = Pixels[I];
                const int Error = FMath::Max3(FMath::Abs(A.R-B.R), FMath::Abs(A.G-B.G), FMath::Abs(A.B-B.B));
                RgbDifferences += Error != 0;
                AlphaDifferences += A.A != B.A;
                MaxRgb = FMath::Max(MaxRgb, Error);
            }
            AddInfo(FString::Printf(TEXT("Compared %d pixels, maximum RGB byte difference %d"), Pixels.Num(), MaxRgb));
            FString Evidence;
            if ((RgbDifferences || AlphaDifferences) && FParse::Value(FCommandLine::Get(), TEXT("SkirmballSpriteEvidence="), Evidence))
            {
                for (int Pass = 0; Pass < 2; ++Pass)
                {
                    TArray64<uint8> Encoded;
                    FImageUtils::PNGCompressImageArray(Target->SizeX, Target->SizeY, Pass ? Pixels : Control, Encoded);
                    TestTrue(TEXT("Saved sprite comparison"), FFileHelper::SaveArrayToFile(Encoded,
                        *(Evidence / (Pass ? TEXT("candidate.png") : TEXT("material.png")))));
                }
            }
            TestEqual(TEXT("Court, goal, rotated lamps, clipped players and both KO scanners"), RgbDifferences, 0);
            TestEqual(TEXT("Retain material coverage alpha"), AlphaDifferences, 0);
        }
    }
    return true;
}
#endif
