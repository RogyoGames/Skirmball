#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER

#include "AssistMarkers.h"
#include "../Match/StadiumFleet.h"
#include "../Network/RemoteMatchHistory.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballAssistMarkersTest, "Skirmball.Stadium.AssistMarkers",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballAssistMarkersTest::RunTest(const FString&)
{
    FMatchFrame Frame, Received;
    Frame.HomeSize = 2;
    Frame.Players = {{-300,0}, {0,0}, {200,100}, {400,0}};
    Frame.Velocities.SetNumZeroed(4);
    Frame.Status.Init(150, 4);
    Frame.Pose.SetNumZeroed(4);
    Frame.Heading.SetNumZeroed(4);
    Frame.Equipment.SetNumZeroed(4);
    Frame.Gestures.SetNum(4);
    Frame.Carrier = 0;
    Frame.Gestures[0].Receiver = 1;
    Frame.Robots = {{400,100}};
    Frame.RobotViews.SetNum(1);
    Frame.RobotViews[0].Id = 9001;
    Frame.RobotViews[0].Role = static_cast<uint8>(Skirmball::EFleetRole::Rapid);
    for (int Seat : {0,1})
    {
        Frame.Gestures[Seat].AimKind = FChallengerGesture::LockedAim;
        Frame.Gestures[Seat].Target = 9001;
    }
    Frame.Gestures[2].AimKind = FChallengerGesture::ManualAim;
    Frame.Gestures[2].AimPoint = {-409,275};
    Frame.Gestures[3].AimKind = FChallengerGesture::GroundAim;
    Frame.Gestures[3].AimPoint = {387,-256};
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes);
    bool Valid = false;
    Frame.NetSerialize(Writer, nullptr, Valid);
    if (!TestTrue(TEXT("Writes mixed assist states"), Valid)) { return false; }
    FMemoryReader Reader(Bytes);
    Received.NetSerialize(Reader, nullptr, Valid);
    if (!TestTrue(TEXT("Reads mixed assist states"), Valid)) { return false; }
    TestEqual(TEXT("Robot identity survives compaction and transport"), Received.Gestures[0].Target, 9001);
    TestEqual(TEXT("Manual sight point survives transport"), Received.Gestures[2].AimPoint, FIntPoint(-409,275));
    TestEqual(TEXT("Placement point survives transport"), Received.Gestures[3].AimPoint, FIntPoint(387,-256));

    int Seats[] = {0,1,INDEX_NONE,INDEX_NONE};
    const FVector2D Positions[] = {{-3,0},{0,0},{2,1},{4,0}};
    FAssistMarkers Markers;
    Markers.Load();
    const FMatchView View {Received, Received, 0., 0.f};
    Markers.Update(View, Seats, Positions, nullptr, 0.f, 1.f);
    TestTrue(TEXT("A new lock expands by 63 centimetres"), FMath::IsNearlyEqual(Markers.Locks[0].Width, 2.f * (.855f + .63f + .117f + .08f)));
    TestTrue(TEXT("Two couch pilots targeting one robot have separate rings"), FMath::IsNearlyEqual(Markers.Locks[1].Width - Markers.Locks[0].Width, .44f, .00001f));
    TestFalse(TEXT("Couch locks go below actors"), Markers.Locks[0].bForeground);
    TestEqual(TEXT("The pass receiver follows the displayed teammate"), Markers.Receiver.At, Positions[1]);
    Markers.Update(View, Seats, Positions, nullptr, 0.f, 1.22f);
    TestTrue(TEXT("Acquisition settles at 220 ms"), FMath::IsNearlyEqual(Markers.Receiver.Width, 2.f * (.79f + .155f + .08f)));

    UWorld* World = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
    }
    if (!TestNotNull(TEXT("Packaged game viewport world"), World)) { return false; }
    auto* Target = UKismetRenderingLibrary::CreateRenderTarget2D(World, 256, 256, RTF_RGBA8);
    if (!TestNotNull(TEXT("Canvas surface"), Target)) { return false; }
    UKismetRenderingLibrary::ClearRenderTarget2D(World, Target, FLinearColor::Black);
    UCanvas* Canvas = nullptr;
    FVector2D Size;
    FDrawToRenderTargetContext Context;
    UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(World, Target, Canvas, Size, Context);
    if (!TestNotNull(TEXT("Canvas for rasterized assistance"), Canvas)) { return false; }
    Markers.Draw(*Canvas, {128,128}, 50.f, false);
    UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(World, Context);
    TArray<FColor> Pixels;
    if (!TestTrue(TEXT("Read cooked material pixels"), Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels)) ||
        !TestEqual(TEXT("Complete test surface"), Pixels.Num(), 256*256)) { return false; }
    FString ImagePath;
    if (FParse::Value(FCommandLine::Get(), TEXT("SkirmballAssistScreenshot="), ImagePath))
    {
        TArray64<uint8> Encoded;
        FImageUtils::PNGCompressImageArray(256, 256, Pixels, Encoded);
        TestTrue(TEXT("Wrote the cooked marker pixels"), FFileHelper::SaveArrayToFile(Encoded, *ImagePath));
    }
    int Golden = 0, Outside = 0, BrightSectors = 0;
    bool Sectors[32]{};
    for (int Y = 68; Y <= 188; ++Y)
    {
        for (int X = 68; X <= 188; ++X)
        {
            const FColor Pixel = Pixels[Y * 256 + X];
            if (Pixel.R < 140 || Pixel.G < 75 || Pixel.B * 1.2f >= Pixel.G) { continue; }
            const float DX = X + .5f - 128, DY = Y + .5f - 128;
            const float Radius = FMath::Sqrt(DX * DX + DY * DY);
            ++Golden;
            if (Radius < 33.f || Radius > 46.f) { ++Outside; }
            const int Sector = FMath::FloorToInt((FMath::Atan2(DY, DX) + PI) * (32.f / (2.f * PI))) % 32;
            Sectors[Sector] = true;
        }
    }
    for (bool Filled : Sectors) { BrightSectors += Filled ? 1 : 0; }
    AddInfo(FString::Printf(TEXT("Receiver: %d gold pixels, %d outside the authored radius, %d occupied sectors"), Golden, Outside, BrightSectors));
    TestTrue(TEXT("Four gold arcs are drawn in the expected radial band"), Golden > 360 && Outside == 0);
    TestTrue(TEXT("Separated rounded arcs leave angular gaps"), BrightSectors >= 16 && BrightSectors <= 28);
    Seats[0] = INDEX_NONE;
    Seats[1] = INDEX_NONE;
    Seats[2] = 0;
    Markers.Update(View, Seats, Positions, nullptr, 0.f, 2.f);
    TestTrue(TEXT("Manual correction appears above actors"), Markers.Placements[0].bForeground);
    TestEqual(TEXT("Manual sight uses its transmitted location"), Markers.Placements[0].At, FVector2D(-4.09,2.75));
    Seats[2] = INDEX_NONE;
    Seats[3] = 0;
    Markers.Update(View, Seats, Positions, nullptr, 0.f, 2.1f);
    TestFalse(TEXT("Equipment placement stays on the ground"), Markers.Placements[0].bForeground);
    TestEqual(TEXT("A released local lock clears its target"), Markers.Locks[0].Target, INDEX_NONE);
    return true;
}
#endif
