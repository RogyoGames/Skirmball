#include "StadiumLight.h"
#include "ChallengerMarkers.h"
#include "../Network/MatchState.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "UObject/GCObject.h"

namespace
{
constexpr int CueCount = 116;
const FVector2D CourtSize(101.3333333333, 83.3333333333);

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
        Mask.Num() != 912 * 750 * 4)
    {
        return;
    }
    Field = DataTexture(912, 750, PF_R8G8B8A8, Mask, TF_Nearest);
    Stage = DataTexture(CueCount, 1, PF_A32B32G32R32F, {}, TF_Nearest);
    Head = FImageUtils::ImportFileAsTexture2D(Root / TEXT("MovingHead.png"));
    if (!Field || !Stage || !Head)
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
    CourtMaterial = Instance(0);
    GoalMaterial = Instance(2);
    AudienceMaterial = Instance(5);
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
    Collector.AddReferencedObject(Stage);
    Collector.AddReferencedObject(Head);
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

void FStadiumLight::SetCues(const float *Cues)
{
    if (!Stage || !Cues)
    {
        return;
    }
    constexpr uint32 Pitch = CueCount * sizeof(float) * 4;
    auto *Copy = static_cast<uint8 *>(FMemory::Malloc(Pitch));
    FMemory::Memcpy(Copy, Cues, Pitch);
    static const FUpdateTextureRegion2D Region(0, 0, 0, 0, CueCount, 1);
    Stage->UpdateTextureRegions(0, 1, &Region, Pitch, sizeof(float) * 4, Copy,
                                [](uint8 *Bytes, const FUpdateTextureRegion2D *) { FMemory::Free(Bytes); });
    for (int I = 0; I < 2; ++I)
    {
        const float *Aim = Cues + (14 + 2 * I) * 4;
        HeadAngles[I] =
            -90.f - FMath::RadiansToDegrees(FMath::Atan2(Aim[1] - (I ? 4.f : -4.f), Aim[0] - (I ? 43.f : -43.f)));
    }
    bReady = true;
}

void FStadiumLight::DrawWorld(UCanvas &Canvas, UMaterialInstanceDynamic &Mat, UTexture2D &Texture, FVector2D Position,
                              FVector2D Extent, FVector2D Center, float Scale, float Angle)
{
    Mat.SetTextureParameterValue(TEXT("Art"), &Texture);
    Mat.SetVectorParameterValue(
        TEXT("Rect"), FLinearColor(Position.X - Extent.X * .5, Position.Y + Extent.Y * .5, Extent.X, -Extent.Y));
    const auto Corner = Center + FVector2D(Position.X, -Position.Y) * Scale - Extent * (.5 * Scale);
    Canvas.K2_DrawMaterial(&Mat, Corner, Extent * Scale, {0, 0}, {1, 1}, Angle, {.5, .5});
}

bool FStadiumLight::DrawCourt(UCanvas &Canvas, UTexture2D &Court, FVector2D Center, float Scale)
{
    if (!bReady)
    {
        return false;
    }
    DrawWorld(Canvas, *CourtMaterial, Court, {}, CourtSize, Center, Scale);
    const FVector2D Size(Head->GetSizeX() / 72., Head->GetSizeY() / 72.);
    for (int I = 0; I < 2; ++I)
    {
        DrawWorld(Canvas, *Heads[I], *Head, I ? FVector2D(43, 4) : FVector2D(-43, -4), Size, Center, Scale,
                  HeadAngles[I]);
    }
    return true;
}

bool FStadiumLight::DrawGoal(UCanvas &Canvas, UTexture2D &Markings, const FMatchFrame &Frame, FVector2D Center,
                             float Scale, float GoalAge)
{
    if (!bReady)
    {
        return false;
    }
    GoalMaterial->SetVectorParameterValue(TEXT("TeamColor"), FChallengerMarkers::TeamColor(Frame.LastScorer == 0));
    GoalMaterial->SetVectorParameterValue(
        TEXT("CueData"), FLinearColor(GoalAge, Frame.LastScorer == 0 ? 1.f : -1.f, 0, 0));
    DrawWorld(Canvas, *GoalMaterial, Markings, {}, CourtSize, Center, Scale);
    return true;
}

bool FStadiumLight::DrawActor(UCanvas &Canvas, int Seat, UTexture2D &Art, FVector2D Corner, float ScreenWidth,
                              FVector2D World, float Width)
{
    if (!bReady || Seat < 0 || Seat >= 8)
    {
        return false;
    }
    auto &Mat = *Actors[Seat];
    Mat.SetTextureParameterValue(TEXT("Art"), &Art);
    Mat.SetVectorParameterValue(TEXT("Rect"), FLinearColor(World.X - Width * .5f, World.Y - Width * .5f, Width, Width));
    Canvas.K2_DrawMaterial(&Mat, Corner, {ScreenWidth, ScreenWidth}, {0, 1}, {1, -1});
    return true;
}
