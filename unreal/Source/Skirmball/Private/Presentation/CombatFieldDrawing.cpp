#include "CombatFieldDrawing.h"
#include "SpriteViewport.h"
#include "Misc/Paths.h"
#include "GlobalRenderResources.h"
#include "../Match/SportCourt.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "RenderUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/GCObject.h"
#if !UE_SERVER
#include "CombatFieldBatch.h"
#include "TextureResource.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarBatchedCombat(TEXT("Skirmball.BatchedCombat"), 1,
    TEXT("Draw floor-masked combat effects with a common Canvas shader."));
#endif

void FCombatFieldDrawing::Load()
{
    Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/StadiumMaterials/M_StadiumLook.M_StadiumLook"));
    Mask = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("StadiumMedia/CombatFieldMask.png"));
    if (!ensureMsgf(Base && Mask, TEXT("Missing combat field material or floor mask"))) { return; }
    Mask->AddressX = TA_Clamp; Mask->AddressY = TA_Clamp; Mask->Filter = TF_Bilinear; Mask->UpdateResource();
}

void FCombatFieldDrawing::Register(UTexture2D* Art)
{
    if (!Base || !Mask || !Art || Materials.Contains(Art)) { return; }
    auto* Material = UMaterialInstanceDynamic::Create(Base, Art);
    Material->SetTextureParameterValue(TEXT("Art"), Art);
    Material->SetTextureParameterValue(TEXT("Boundary"), Mask);
    Material->SetScalarParameterValue(TEXT("Mode"), 8.f);
    Materials.Add(Art, FMaskedArt{Material});
}

void FCombatFieldDrawing::Collect(FReferenceCollector& Collector)
{
    Collector.AddReferencedObject(Base);
    Collector.AddReferencedObject(Mask);
    for (auto& Entry : Materials)
    {
        Collector.AddReferencedObject(Entry.Key);
        Collector.AddReferencedObject(Entry.Value.Material);
    }
}

FCombatFieldView FCombatFieldDrawing::Project(UCanvas& Canvas, FVector2D Origin, float Scale)
{
    const float Width = Skirmball::FSportCourt::Width() * Scale, Height = Skirmball::FSportCourt::Height() * Scale;
    const FLinearColor UV(.5f - Origin.X / Width, .5f - Origin.Y / Height, 1.f / Width, 1.f / Height);
    return {*this, Canvas, UV, Mask.Get()};
}

const FMaterialRenderProxy* FCombatFieldDrawing::MaterialFor(UTexture2D* Art, FLinearColor ScreenToMask)
{
    auto* Surface = Materials.Find(Art);
    if (!Surface) { return nullptr; }
    if (Surface->ScreenToMask != ScreenToMask)
    {
        Surface->Material->SetVectorParameterValue(TEXT("Rect"), ScreenToMask);
        Surface->ScreenToMask = ScreenToMask;
    }
    return Surface->Material->GetRenderProxy();
}

FCombatFieldView::FCombatFieldView(FCombatFieldDrawing& Drawing, UCanvas& Target, FLinearColor Transform, UTexture2D* Boundary)
    : Field(Drawing), Canvas(Target), ScreenToMask(Transform), Quad(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture)
{
#if !UE_SERVER
    if (Boundary && CVarBatchedCombat.GetValueOnGameThread() != 0)
    {
        Batch = Skirmball::MakeCombatFieldBatch(Canvas, *Boundary, ScreenToMask);
        if (Batch) { return; }
    }
#endif
    Quad.TriangleList.SetNum(2);
}

void FCombatFieldView::Sprite(UTexture2D* Art, FVector2D Corner, FVector2D Size, FVector2D UV, FVector2D UVSize,
                              float Yaw, FLinearColor Color) const
{
    if (!Art || !Art->GetResource() || !Skirmball::ShouldDrawSprite(Canvas, Corner, Size, {.5, .5}, Yaw)) { return; }
    // Canvas triangle materials receive vertex colour and opacity independently for every shot in a batch.
    const FVector2D Center = Corner + Size * .5;
    double Sin = 0., Cos = 1.;
    FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(double(Yaw)));
    FVector2D Positions[4], Texels[4];
    for (int I = 0; I < 4; ++I)
    {
        const FVector2D Fraction(I & 1, I >> 1);
        const auto Offset = (Fraction - FVector2D(.5,.5)) * Size;
        Positions[I] = Center + FVector2D(Cos * Offset.X - Sin * Offset.Y, Sin * Offset.X + Cos * Offset.Y);
        Texels[I] = UV + Fraction * UVSize;
    }
#if !UE_SERVER
    if (Batch)
    {
        Skirmball::DrawCombatQuad(Canvas, *Batch, *Art->GetResource(), Positions, Texels, Color);
        return;
    }
#endif
    Quad.MaterialRenderProxy = Field.MaterialFor(Art, ScreenToMask);
    if (!Quad.MaterialRenderProxy) { return; }
    const auto Fill = [&](int Index, int A, int B, int C)
    {
        auto& Face = Quad.TriangleList[Index];
        Face.V0_Pos = Positions[A]; Face.V1_Pos = Positions[B]; Face.V2_Pos = Positions[C];
        Face.V0_UV = Texels[A]; Face.V1_UV = Texels[B]; Face.V2_UV = Texels[C];
        Face.V0_Color = Face.V1_Color = Face.V2_Color = Color;
    };
    Fill(0, 0, 1, 2);
    Fill(1, 2, 1, 3);
    Canvas.DrawItem(Quad);
}
