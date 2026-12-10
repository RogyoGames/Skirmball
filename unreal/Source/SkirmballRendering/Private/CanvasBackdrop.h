#pragma once

#include "CanvasRender.h"
#include "Engine/Canvas.h"
#include "RenderGraphUtils.h"
#include "UnrealClient.h"

namespace Skirmball::Rendering
{
// Read just the affected part of the current canvas. The saved background is a raw view
// so the shader can decode a display buffer once, independently of its sRGB view flag.
struct FCanvasBackdrop
{
    explicit FCanvasBackdrop(FCanvas& Batch)
        : Transform(Batch.GetFullTransform()), FeatureLevel(Batch.GetFeatureLevel()),
          bDisplayEncoded(Batch.GetRenderTarget()->GetDisplayGamma() > 1.f) {}

    static bool Supports(FCanvas* Batch)
    {
        return Batch && Batch->GetFeatureLevel() >= ERHIFeatureLevel::SM5 && Batch->GetRenderTarget() &&
            !Batch->GetRenderTarget()->GetSceneHDREnabled();
    }

    FVector2D ToViewport(FVector2D Point, FIntRect Viewport) const
    {
        const FVector4 Clip = Transform.TransformFVector4(FVector4(Point.X, Point.Y, 0., 1.));
        return FVector2D(Viewport.Min) + FVector2D(Viewport.Size()) *
            FVector2D(.5 + .5 * Clip.X / Clip.W, .5 - .5 * Clip.Y / Clip.W);
    }

    static FIntRect VisibleBounds(FCanvasRenderContext& Context, FVector2D Min, FVector2D Max)
    {
        FIntRect Bounds(FMath::FloorToInt(Min.X), FMath::FloorToInt(Min.Y),
            FMath::CeilToInt(Max.X), FMath::CeilToInt(Max.Y));
        Bounds.Clip(Context.GetViewportRect());
        Bounds.Clip(FIntRect(FIntPoint::ZeroValue, Context.GetRenderTarget()->Desc.Extent));
        if (Context.GetScissorRect().Area() > 0) { Bounds.Clip(Context.GetScissorRect()); }
        return Bounds;
    }

    template<class TParameters>
    void Bind(FCanvasRenderContext& Context, FIntRect Area, TParameters& Parameters) const
    {
        FRDGTextureRef Target = Context.GetRenderTarget();
        const auto CopyDesc = FRDGTextureDesc::Create2D(Area.Size(), Target->Desc.Format,
            FClearValueBinding::None, TexCreate_ShaderResource);
        Parameters.Background = Context.GraphBuilder.CreateTexture(CopyDesc, TEXT("Skirmball.CanvasBackground"));
        FRHICopyTextureInfo Copy;
        Copy.SourcePosition = FIntVector(Area.Min.X, Area.Min.Y, 0);
        Copy.SourceSliceIndex = FMath::Max<int32>(0, Context.GetSliceIndex());
        Copy.Size = FIntVector(Area.Width(), Area.Height(), 1);
        AddCopyTexturePass(Context.GraphBuilder, Target, Parameters.Background, Copy);
        Parameters.CopyOrigin = Area.Min;
        const bool bSRGBTarget = EnumHasAnyFlags(Target->Desc.Flags, TexCreate_SRGB);
        Parameters.DisplayEncoded = bDisplayEncoded || bSRGBTarget;
        Parameters.EncodeOutput = bDisplayEncoded && !bSRGBTarget;
        Parameters.RenderTargets[0] = FRenderTargetBinding(Target, ERenderTargetLoadAction::ELoad, 0, Context.GetSliceIndex());
    }

    FMatrix Transform;
    ERHIFeatureLevel::Type FeatureLevel;
    bool bDisplayEncoded;
};

template<class TLayer>
class TCanvasLayerItem final : public FCanvasBaseRenderItem
{
public:
    explicit TCanvasLayerItem(TLayer&& InLayer) : Layer(MoveTemp(InLayer)) {}

    bool Render_GameThread(const FCanvas*, FCanvasRenderThreadScope& Scope) override
    {
        Scope.EnqueueRenderCommand([Submission = Layer](FCanvasRenderContext& Context) { Submission.Render(Context); });
        return true;
    }

    bool Render_RenderThread(FCanvasRenderContext& Context, FMeshPassProcessorRenderState&, const FCanvas*) override
    {
        Layer.Render(Context);
        return true;
    }
private:
    TLayer Layer;
};

template<class TLayer>
void Submit(FCanvas& Canvas, TLayer&& Layer)
{
    Canvas.GetSortElement(Canvas.TopDepthSortKey()).RenderBatchArray.Add(new TCanvasLayerItem<TLayer>(MoveTemp(Layer)));
}
}
