#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"
#include "CanvasItem.h"
#if !UE_SERVER
#include "BatchedElements.h"
#endif

class UCanvas;
class UTexture2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class FCombatFieldDrawing;
class FReferenceCollector;

struct FCombatFieldView
{
    FCombatFieldView(FCombatFieldDrawing& Drawing, UCanvas& Target, FLinearColor ScreenToMask, UTexture2D* Boundary);
    FCombatFieldView(const FCombatFieldView&) = delete;
#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
    bool UsesBatchedSprites() const { return Batch.IsValid(); }
#endif
    void Sprite(UTexture2D* Art, FVector2D Corner, FVector2D Size, FVector2D UV, FVector2D UVSize,
                float Yaw, FLinearColor Color = FLinearColor::White) const;
private:
    FCombatFieldDrawing& Field;
    UCanvas& Canvas;
    FLinearColor ScreenToMask;
    mutable FCanvasTriangleItem Quad;
#if !UE_SERVER
    TRefCountPtr<FBatchedElementParameters> Batch;
#endif
};

class FCombatFieldDrawing
{
public:
    void Load();
    void Register(UTexture2D* Art);
    void Collect(FReferenceCollector& Collector);
    FCombatFieldView Project(UCanvas& Canvas, FVector2D Origin, float Scale);
    const FMaterialRenderProxy* MaterialFor(UTexture2D* Art, FLinearColor ScreenToMask);
private:
    TObjectPtr<UTexture2D> Mask;
    TObjectPtr<UMaterialInterface> Base;
    struct FMaskedArt
    {
        TObjectPtr<UMaterialInstanceDynamic> Material;
        FLinearColor ScreenToMask = FLinearColor::Transparent;
    };
    TMap<TObjectPtr<UTexture2D>, FMaskedArt> Materials;
};
