#include "StadiumLight.h"
#include "SpriteViewport.h"
#include "Misc/Paths.h"
#include "RescueDrawing.h"
#include "StadiumDrawing.h"
#include "../Match/SportMatch.h"
#include "../Match/SportCourt.h"
#include "ChallengerMarkers.h"
#include "../Network/MatchState.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "UObject/GCObject.h"
#if !UE_SERVER
#include "StadiumSprite.h"
#include "HAL/IConsoleManager.h"
#endif

namespace
{
constexpr float SportCourtMode = 10.f;
constexpr float ApproachLampMode = 11.f;
constexpr int LightingCues = 116;
constexpr int BoundaryHeader = LightingCues;
constexpr int WallPulses = BoundaryHeader + 1 + Skirmball::FSportMatch::MaxPlayers;
constexpr int SurfaceCue = WallPulses + 4;
constexpr int SurfaceGeometry = SurfaceCue + 1;
constexpr int CueCount = SurfaceGeometry + 1;
#if !UE_SERVER
TAutoConsoleVariable<int32> CVarBatchedChallengers(TEXT("Skirmball.BatchedChallengers"), 1,
    TEXT("Render Challenger lighting through the Canvas simple-element shader."));
TAutoConsoleVariable<int32> CVarBatchedSurface(TEXT("Skirmball.BatchedSurface"), 1,
    TEXT("Draw the sport floor and its lighting maps through a Canvas simple element."));
TAutoConsoleVariable<int32> CVarBatchedCourt(TEXT("Skirmball.BatchedCourt"), 0,
    TEXT("Draw moving lights and goal circuits as Canvas sprites over the court material."));
#endif
const FVector2D CourtSize(Skirmball::FSportCourt::Width(), Skirmball::FSportCourt::Height());

UTexture2D *DataTexture(int Width, int Height, EPixelFormat Format, TConstArrayView64<uint8> Bytes,
                        TextureFilter Filter)
{
    auto *Texture = UTexture2D::CreateTransient(Width, Height, Format, NAME_None, Bytes);
    if (!Texture)
    {
        return nullptr;
    }
    Texture->SRGB = false;
    Texture->NeverStream = true;
    Texture->Filter = Filter;
    Texture->AddressX = TA_Clamp;
    Texture->AddressY = TA_Clamp;
    Texture->UpdateResource();
    return Texture;
}
} // namespace

void FStadiumLight::Load(UObject &Owner)
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    auto *Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/StadiumMaterials/M_StadiumLook.M_StadiumLook"));
    TArray<uint8> Mask;
    if (!Base || !FFileHelper::LoadFileToArray(Mask, *(Root / TEXT("StadiumField.bytes"))) ||
        Mask.Num() != 912 * 588 * 4)
    {
        return;
    }
    Field = DataTexture(912, 588, PF_R8G8B8A8, Mask, TF_Nearest);
    Stage = DataTexture(CueCount, 1, PF_A32B32G32R32F, {}, TF_Nearest);
    Head = FImageUtils::ImportFileAsTexture2D(Root / TEXT("MovingHead.png"));
    ApproachLamps = FImageUtils::ImportFileAsTexture2D(Root / TEXT("RobotLenses.png"));
    if (ensureMsgf(ApproachLamps, TEXT("Missing robot threshold lamp atlas")))
    {
        ApproachLamps->SRGB = false;
        ApproachLamps->Filter = TF_Bilinear;
        ApproachLamps->AddressX = ApproachLamps->AddressY = TA_Clamp;
        ApproachLamps->UpdateResource();
    }
    BoundaryMask = FImageUtils::ImportFileAsTexture2D(Root / TEXT("BoundaryResponse.png"));
    if (BoundaryMask)
    {
        BoundaryMask->SRGB = false;
        BoundaryMask->Filter = TF_Bilinear;
        BoundaryMask->UpdateResource();
    }
    if (!Field || !Stage || !Head || !BoundaryMask)
    {
        return;
    }
    const auto Instance = [&](float Mode) {
        auto *Material = UMaterialInstanceDynamic::Create(Base, &Owner);
        Material->SetTextureParameterValue(TEXT("Field"), Field);
        Material->SetTextureParameterValue(TEXT("Stage"), Stage);
        Material->SetScalarParameterValue(TEXT("Mode"), Mode);
        return Material;
    };
    Circuits = LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/LightCircuits.LightCircuits"));
    Fixtures = LoadObject<UTexture2D>(nullptr, TEXT("/Game/StadiumMaterials/WallFixtures.WallFixtures"));
    if (!ensureMsgf(Circuits && Fixtures, TEXT("Missing cooked sport court lighting maps"))) { return; }
    CourtMaterial = Instance(SportCourtMode);
    CourtMaterial->SetTextureParameterValue(TEXT("Boundary"), BoundaryMask);
    CourtMaterial->SetTextureParameterValue(TEXT("Circuits"), Circuits);
    CourtMaterial->SetTextureParameterValue(TEXT("Fixtures"), Fixtures);
    GoalMaterial = Instance(2);
    AudienceMaterial = Instance(5);
    for (auto& Lamp : ApproachMaterials) { Lamp = Instance(ApproachLampMode); }
    for (int I = 0; I < 2; ++I)
    {
        Heads[I] = Instance(3 + I);
    }
    for (auto &Actor : Actors)
    {
        Actor = Instance(1);
    }
}

void FStadiumLight::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObject(Field);
    Collector.AddReferencedObject(Circuits);
    Collector.AddReferencedObject(Fixtures);
    Collector.AddReferencedObject(BoundaryMask);
    Collector.AddReferencedObject(Stage);
    Collector.AddReferencedObject(Head);
    Collector.AddReferencedObject(ApproachLamps);
    for (auto& Lamp : ApproachMaterials) { Collector.AddReferencedObject(Lamp); }
    Collector.AddReferencedObject(CourtMaterial);
    Collector.AddReferencedObject(GoalMaterial);
    Collector.AddReferencedObject(AudienceMaterial);
    for (auto &Mat : Heads)
    {
        Collector.AddReferencedObject(Mat);
    }
    for (auto &Mat : Actors)
    {
        Collector.AddReferencedObject(Mat);
    }
}

const FMaterialRenderProxy* FStadiumLight::Audience(UTexture2D& Sheet, FVector2D Center, float Scale)
{
    if (!bReady || Scale <= 0) { return nullptr; }
    AudienceMaterial->SetTextureParameterValue(TEXT("Art"), &Sheet);
    AudienceMaterial->SetVectorParameterValue(TEXT("Rect"), FLinearColor(-Center.X/Scale, Center.Y/Scale, 1.f/Scale, -1.f/Scale));
    return AudienceMaterial->GetRenderProxy();
}

void FStadiumLight::SetCues(const float* Cues, const FMatchView& View, const Skirmball::FSportMatch* Local, float MatchSeconds,
                            TConstArrayView<FVector2D> Positions, float Elapsed, float GoalAge)
{
    if (!CourtMaterial || !Stage || !Cues)
    {
        return;
    }
    constexpr uint32 Pitch = CueCount * sizeof(float) * 4;
    auto *Copy = static_cast<uint8 *>(FMemory::Malloc(Pitch));
    FMemory::Memcpy(Copy, Cues, LightingCues * 4 * sizeof(float));
    auto* Desk = reinterpret_cast<float*>(Copy);
    const float FinishAge = View.From.bFinished ? FMath::Max(0.f, MatchSeconds - View.From.FinishedAtTick / 60.f) : 0.f;
    Direction.Apply(Desk, View.From, Positions, Local ? Local->Ball().Carrier : View.Ball.State.Carrier, Elapsed, GoalAge, FinishAge);
    const float Gain = FMath::Sqrt(FMath::Clamp(Desk[3], 0.f, 1.f));
    FloorColor = FLinearColor(Desk[0] * Gain, Desk[1] * Gain, Desk[2] * Gain);
    auto* Values = Desk + BoundaryHeader * 4;
    FMemory::Memzero(Values,(WallPulses - BoundaryHeader) * 4 * sizeof(float));
    FMemory::Memcpy(Desk + WallPulses * 4, Cues + LightingCues * 4, 4 * sizeof(FVector4f));
    const auto Score = Direction.SurfaceCue();
    FMemory::Memcpy(Desk + SurfaceCue * 4, &Score, sizeof(Score));
    const FVector4f Geometry(Skirmball::FSportCourt::GoalLine(), Skirmball::FSportCourt::RestartRadius() + 1.f, 0.f, 0.f);
    FMemory::Memcpy(Desk + SurfaceGeometry * 4, &Geometry, sizeof(Geometry));
    const auto Color = FStadiumDrawing::RestartColor(View.From);
    Values[1] = Color.R; Values[2] = Color.G; Values[3] = Color.B;
    int Count = 0;
    for (int Seat = 0; Seat < View.From.Gestures.Num() && Seat < Skirmball::FSportMatch::MaxPlayers; ++Seat)
    {
        const auto& G = View.From.Gestures[Seat];
        if (!G.Boundary) { continue; }
        const float Age = Local ? MatchSeconds - Local->Player(Seat).Recoil.StartSeconds : View.Age(G.RecoilTick);
        if (Age < 0.f || Age >= .56f) { continue; }
        const int OpposingTeam = Seat < View.From.HomeSize ? 1 : 0;
        auto* Contact = Values+4*(1+Count++);
        Contact[0] = G.RecoilContact.X*.01f; Contact[1] = G.RecoilContact.Y*.01f;
        Contact[2] = Age; Contact[3] = G.Boundary == 1 ? 0 : (G.Boundary == 2 ? 1 : 3) + OpposingTeam;
    }
    Values[0] = Count;
    static const FUpdateTextureRegion2D Region(0, 0, 0, 0, CueCount, 1);
    for (int I = 0; I < 2; ++I)
    {
        const float *Aim = Desk + (14 + 2 * I) * 4;
        HeadAngles[I] =
            -90.f - FMath::RadiansToDegrees(FMath::Atan2(Aim[1] - (I ? 4.f : -4.f), Aim[0] - (I ? 43.f : -43.f)));
    }
    Stage->UpdateTextureRegions(0, 1, &Region, Pitch, sizeof(float) * 4, Copy,
                                [](uint8 *Bytes, const FUpdateTextureRegion2D *) { FMemory::Free(Bytes); });
    bReady = true;
}

void FStadiumLight::DrawWorld(UCanvas &Canvas, UMaterialInstanceDynamic &Mat, UTexture2D &Texture, FVector2D Position,
                              FVector2D Extent, FVector2D Center, float Scale, float Mode, float Angle,
                              FLinearColor CueData, FLinearColor TeamColor, float CentreRadius)
{
    const auto Size = Extent * Scale;
    const auto Corner = Center + FVector2D(Position.X, -Position.Y) * Scale - Size * .5;
    if (!Skirmball::ShouldDrawSprite(Canvas, Corner, Size, {.5, .5}, Angle)) { return; }
    const FLinearColor Rect(Position.X - Extent.X * .5, Position.Y + Extent.Y * .5, Extent.X, -Extent.Y);
#if !UE_SERVER
    if (Mode == SportCourtMode && CVarBatchedSurface.GetValueOnGameThread())
    {
        const Skirmball::FStadiumSurfaceMaps Maps{Circuits, Fixtures};
        if (Skirmball::DrawStadiumSprite(Canvas, Texture, *Stage, *Field, BoundaryMask, Corner, Size,
            {Rect, CueData, TeamColor, Mode, CentreRadius}, false, 0.f, 0.f, &Maps)) { return; }
    }
    if ((Mode == ApproachLampMode || (Mode >= 2.f && Mode <= 4.f && CVarBatchedCourt.GetValueOnGameThread())) &&
        Skirmball::DrawStadiumSprite(Canvas, Texture, *Stage, *Field, BoundaryMask, Corner, Size,
            {Rect, CueData, TeamColor, Mode, CentreRadius}, false, Angle)) { return; }
#endif
    Mat.SetTextureParameterValue(TEXT("Art"), &Texture);
    Mat.SetVectorParameterValue(TEXT("Rect"), Rect);
    if (Mode == ApproachLampMode) { Mat.SetVectorParameterValue(TEXT("CueData"), CueData); }
    if (Mode == 2.f)
    {
        Mat.SetVectorParameterValue(TEXT("TeamColor"), TeamColor);
        Mat.SetVectorParameterValue(TEXT("CueData"), CueData);
        Mat.SetScalarParameterValue(TEXT("CentreRadius"), CentreRadius);
    }
    Canvas.K2_DrawMaterial(&Mat, Corner, Size, {0, 0}, {1, 1}, Angle, {.5, .5});
}

bool FStadiumLight::DrawCourt(UCanvas &Canvas, UTexture2D &Court, FVector2D Center, float Scale)
{
    if (!bReady)
    {
        return false;
    }
    DrawWorld(Canvas, *CourtMaterial, Court, {}, CourtSize, Center, Scale, SportCourtMode);
    const FVector2D Size(Head->GetSizeX() / 72., Head->GetSizeY() / 72.);
    for (int I = 0; I < 2; ++I)
    {
        DrawWorld(Canvas, *Heads[I], *Head, I ? FVector2D(43, 4) : FVector2D(-43, -4), Size, Center, Scale,
                  3.f + I, HeadAngles[I]);
    }
    return true;
}

void FStadiumLight::DrawApproachLamps(UCanvas& Canvas, FVector2D Center, float Scale, int Gate, float Opening)
{
    if (!bReady || !ApproachLamps || Gate < 0 || Gate >= UE_ARRAY_COUNT(ApproachMaterials)) { return; }
    const auto Mount = Skirmball::FSportCourt::Gate(Gate);
    const auto Inward = Skirmball::FSportCourt::Inward(Gate);
    const FVector2D Size(68. / 9., 64. / 9.);
    const FVector2D At = FVector2D(Mount.X, Mount.Y) + FVector2D(Inward.X, Inward.Y) * (Size.Y * .5);
    const float Angle = -FMath::RadiansToDegrees(FMath::Atan2(Inward.X, -Inward.Y));
    DrawWorld(Canvas, *ApproachMaterials[Gate], *ApproachLamps, At, Size, Center, Scale, ApproachLampMode,
        Angle, FLinearColor(float(Gate), 1.5f * FMath::Lerp(.32f, 1.f, Opening), 0.f, 0.f));
}

bool FStadiumLight::ShowsGoalCircuits(const FMatchFrame& Frame, float GoalAge) const
{
    return Direction.VictoryStrength() > 0.f || (Frame.LastScorer >= 0 && GoalAge < Direction.TravelSeconds() + .46f);
}

bool FStadiumLight::DrawGoal(UCanvas &Canvas, UTexture2D &Markings, const FMatchFrame &Frame, FVector2D Center,
                             float Scale, float GoalAge)
{
    if (!bReady)
    {
        return false;
    }
    const float Victory = Direction.VictoryStrength();
    const bool Home = Victory > 0.f ? Frame.Home > Frame.Away : Frame.LastScorer == 0;
    const bool Delivering = !Frame.bFinished && Frame.bWaitingForKickoff && Frame.RestartStepsLeft <= 150;
    const FLinearColor Cue(GoalAge, (Home ? 1.f : -1.f) * Direction.TravelSeconds(), Victory, Delivering ? 1.f : 0.f);
    DrawWorld(Canvas, *GoalMaterial, Markings, {}, CourtSize, Center, Scale, 2.f, 0.f, Cue,
        FChallengerMarkers::TeamColor(Home), Skirmball::FSportCourt::RestartRadius());
    return true;
}

bool FStadiumLight::DrawActor(UCanvas &Canvas, int Seat, UTexture2D &Art, FVector2D Corner, float ScreenWidth,
                              FVector2D World, float Width, const FPatientScan* Patient, float DownAge, bool Home, float UVInset)
{
    if (!bReady || Seat < 0 || Seat >= 8)
    {
        return false;
    }
    const float Mode = Patient ? (Home ? 6.f : 7.f) : 1.f;
    const FLinearColor Rect(World.X - Width * .5f, World.Y - Width * .5f, Width, Width);
    FLinearColor Scan = FLinearColor::Transparent, ScanAxis = FLinearColor::Transparent;
    if (Patient)
    {
        const float Flash = 1.f - FMath::SmoothStep(.033f,.171f,DownAge);
        Scan = FLinearColor(Flash,Patient->Progress,Patient->Active(),Patient->bDelivery);
        ScanAxis = FLinearColor(Patient->Axis.X,Patient->Axis.Y,Patient->Front,1);
    }
#if !UE_SERVER
    if (CVarBatchedChallengers.GetValueOnGameThread() &&
        Skirmball::DrawStadiumSprite(Canvas, Art, *Stage, *Field, nullptr, Corner, {ScreenWidth, ScreenWidth},
            {Rect, Scan, ScanAxis, Mode}, true, 0.f, UVInset))
    {
        return true;
    }
#endif
    auto &Mat = *Actors[Seat];
    Mat.SetScalarParameterValue(TEXT("Mode"), Mode);
    if (Patient)
    {
        Mat.SetVectorParameterValue(TEXT("CueData"), Scan);
        Mat.SetVectorParameterValue(TEXT("TeamColor"), ScanAxis);
    }
    Mat.SetTextureParameterValue(TEXT("Art"), &Art);
    Mat.SetVectorParameterValue(TEXT("Rect"), Rect);
    const float UVSpan = 1.f - 2.f * UVInset;
    Canvas.K2_DrawMaterial(&Mat, Corner, {ScreenWidth, ScreenWidth}, {UVInset, 1.f - UVInset}, {UVSpan, -UVSpan});
    return true;
}
