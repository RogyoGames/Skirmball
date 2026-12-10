#include "ScannerBeam.h"
#include "CanvasBackdrop.h"
#include "Engine/Texture2D.h"
#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "RHIStaticStates.h"
#include "ShaderParameterStruct.h"
#include "TextureResource.h"

namespace
{
class FScannerBeamPS final : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FScannerBeamPS);
    SHADER_USE_PARAMETER_STRUCT(FScannerBeamPS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Background)
        SHADER_PARAMETER_TEXTURE(Texture2D, Art)
        SHADER_PARAMETER_SAMPLER(SamplerState, ArtSampler)
        SHADER_PARAMETER(FVector2f, Lens)
        SHADER_PARAMETER(FVector4f, BarycentricRows)
        SHADER_PARAMETER(float, Opacity)
        SHADER_PARAMETER(FIntPoint, CopyOrigin)
        SHADER_PARAMETER(int32, DisplayEncoded)
        SHADER_PARAMETER(int32, EncodeOutput)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()
public:
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
IMPLEMENT_GLOBAL_SHADER(FScannerBeamPS, "/Project/Private/ScannerBeam.usf", "MainPS", SF_Pixel);

struct FScanLayer
{
    Skirmball::Rendering::FCanvasBackdrop Backdrop;
    const FTexture* Art;
    Skirmball::FScannerBeam Beam;

    void Render(FCanvasRenderContext& Context) const
    {
        const FIntRect Viewport = Context.GetViewportRect();
        const FVector2D Lens = Backdrop.ToViewport(Beam.Lens, Viewport);
        const FVector2D Left = Backdrop.ToViewport(Beam.Left, Viewport);
        const FVector2D Right = Backdrop.ToViewport(Beam.Right, Viewport);
        const FVector2D U = Left - Lens, V = Right - Lens;
        const double Det = U.X * V.Y - U.Y * V.X;
        if (FMath::Abs(Det) < UE_DOUBLE_SMALL_NUMBER) { return; }
        const FIntRect Area = Backdrop.VisibleBounds(Context,
            {FMath::Min3(Lens.X, Left.X, Right.X), FMath::Min3(Lens.Y, Left.Y, Right.Y)},
            {FMath::Max3(Lens.X, Left.X, Right.X), FMath::Max3(Lens.Y, Left.Y, Right.Y)});
        if (Area.Width() <= 0 || Area.Height() <= 0) { return; }

        auto* Parameters = Context.GraphBuilder.AllocParameters<FScannerBeamPS::FParameters>();
        Backdrop.Bind(Context, Area, *Parameters);
        Parameters->Art = Art->TextureRHI;
        Parameters->ArtSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp>::GetRHI();
        Parameters->Lens = FVector2f(Lens);
        Parameters->BarycentricRows = FVector4f(V.Y / Det, -V.X / Det, -U.Y / Det, U.X / Det);
        Parameters->Opacity = Beam.Opacity;
        const auto* Shaders = GetGlobalShaderMap(Backdrop.FeatureLevel);
        TShaderMapRef<FScannerBeamPS> Pixel(Shaders);
        FPixelShaderUtils::AddFullscreenPass(Context.GraphBuilder, Shaders, RDG_EVENT_NAME("Skirmball Scanner Beam"), Pixel, Parameters, Area);
    }
};
}

bool Skirmball::DrawScannerBeam(UCanvas& Canvas, UTexture2D& Art, const FScannerBeam& Beam)
{
    FCanvas* Batch = Canvas.Canvas;
    if (!Rendering::FCanvasBackdrop::Supports(Batch) || !Art.GetResource()) { return false; }
    Rendering::Submit(*Batch, FScanLayer{Rendering::FCanvasBackdrop(*Batch), Art.GetResource(), Beam});
    return true;
}
