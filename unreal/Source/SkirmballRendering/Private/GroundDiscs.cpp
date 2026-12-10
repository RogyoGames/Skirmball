#include "GroundDiscs.h"
#include "CanvasBackdrop.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "RHIStaticStates.h"
#include "ShaderParameterStruct.h"
#include "ShaderCompilerCore.h"
#include "TextureResource.h"

namespace
{
class FGroundDiscsPS final : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FGroundDiscsPS);
    SHADER_USE_PARAMETER_STRUCT(FGroundDiscsPS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Background)
        SHADER_PARAMETER_TEXTURE(Texture2D, Marker)
        SHADER_PARAMETER_SAMPLER(SamplerState, MarkerSampler)
        SHADER_PARAMETER_ARRAY(FVector4f, DiscRects, [Skirmball::MaxGroundDiscs])
        SHADER_PARAMETER_ARRAY(FVector4f, DiscTints, [Skirmball::MaxGroundDiscs])
        SHADER_PARAMETER(FIntPoint, CopyOrigin)
        SHADER_PARAMETER(int32, DiscCount)
        SHADER_PARAMETER(int32, DisplayEncoded)
        SHADER_PARAMETER(int32, EncodeOutput)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()
public:
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
    static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Environment)
    {
        FGlobalShader::ModifyCompilationEnvironment(Parameters, Environment);
        Environment.SetDefine(TEXT("MAX_GROUND_DISCS"), Skirmball::MaxGroundDiscs);
    }
};

IMPLEMENT_GLOBAL_SHADER(FGroundDiscsPS, "/Project/Private/GroundDiscs.usf", "MainPS", SF_Pixel);

struct FDiscLayer
{
    TArray<Skirmball::FGroundDisc, TInlineAllocator<Skirmball::MaxGroundDiscs>> Discs;
    Skirmball::Rendering::FCanvasBackdrop Backdrop;
    const FTexture* Mask;

    void Render(FCanvasRenderContext& Context) const
    {
        const FIntRect Viewport = Context.GetViewportRect();
        auto* Parameters = Context.GraphBuilder.AllocParameters<FGroundDiscsPS::FParameters>();
        FIntRect Area(0, 0, 0, 0);
        int32 Count = 0;
        for (const Skirmball::FGroundDisc& Disc : Discs)
        {
            const FVector2D Radius(Disc.Diameter * .5);
            const FVector2D Min = Backdrop.ToViewport(Disc.Center - Radius, Viewport);
            const FVector2D Max = Backdrop.ToViewport(Disc.Center + Radius, Viewport);
            if (Max.X <= Min.X || Max.Y <= Min.Y) { continue; }
            const FIntRect Bounds = Backdrop.VisibleBounds(Context, Min, Max);
            if (Bounds.Width() <= 0 || Bounds.Height() <= 0) { continue; }
            Parameters->DiscRects[Count] = FVector4f(Min.X, Min.Y, 1. / (Max.X - Min.X), 1. / (Max.Y - Min.Y));
            Parameters->DiscTints[Count] = FVector4f(Disc.Tint.R, Disc.Tint.G, Disc.Tint.B, Disc.Tint.A);
            if (Count == 0) { Area = Bounds; } else { Area.Union(Bounds); }
            ++Count;
        }
        if (!Count) { return; }

        Backdrop.Bind(Context, Area, *Parameters);
        Parameters->Marker = Mask->TextureRHI;
        Parameters->MarkerSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp>::GetRHI();
        Parameters->DiscCount = Count;
        const auto* Shaders = GetGlobalShaderMap(Backdrop.FeatureLevel);
        TShaderMapRef<FGroundDiscsPS> Pixel(Shaders);
        FPixelShaderUtils::AddFullscreenPass(Context.GraphBuilder, Shaders, RDG_EVENT_NAME("Skirmball Ground Markers"), Pixel, Parameters, Area);
    }
};

}

bool Skirmball::DrawGroundDiscs(UCanvas& Canvas, UTexture2D& Mask, TConstArrayView<FGroundDisc> Discs)
{
    FCanvas* Batch = Canvas.Canvas;
    if (!Rendering::FCanvasBackdrop::Supports(Batch) || !Mask.GetResource() || Discs.IsEmpty() || Discs.Num() > MaxGroundDiscs) { return false; }
    FDiscLayer Layer{{}, Rendering::FCanvasBackdrop(*Batch), Mask.GetResource()};
    Layer.Discs.Append(Discs.GetData(), Discs.Num());
    Rendering::Submit(*Batch, MoveTemp(Layer));
    return true;
}
