#include "CombatFieldBatch.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GlobalShader.h"
#include "Math/Vector2DHalf.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "ShaderParameterStruct.h"
#include "ShaderParameterUtils.h"
#include "SimpleElementShaders.h"
#include "TextureResource.h"

namespace
{
class FCombatFieldPS final : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FCombatFieldPS);
    SHADER_USE_PARAMETER_STRUCT(FCombatFieldPS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_TEXTURE(Texture2D, Art)
        SHADER_PARAMETER_SAMPLER(SamplerState, ArtSampler)
        SHADER_PARAMETER_TEXTURE(Texture2D, Boundary)
        SHADER_PARAMETER_SAMPLER(SamplerState, BoundarySampler)
        SHADER_PARAMETER(FVector4f, ScreenToMask)
    END_SHADER_PARAMETER_STRUCT()
public:
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
IMPLEMENT_GLOBAL_SHADER(FCombatFieldPS, "/Project/Private/CombatField.usf", "MainPS", SF_Pixel);

class FCombatFieldParameters final : public FBatchedElementParameters
{
public:
    FCombatFieldParameters(const FTexture& InMask, FLinearColor Transform)
        : Mask(InMask), ScreenToMask(Transform) {}

    void BindShaders(FRHICommandList& Commands, FGraphicsPipelineStateInitializer& Pipeline,
        ERHIFeatureLevel::Type FeatureLevel, const FMatrix& Transform, float, const FMatrix&, const FTexture* Art) override
    {
        const auto* Shaders = GetGlobalShaderMap(FeatureLevel);
        TShaderMapRef<FSimpleElementVS> Vertex(Shaders);
        TShaderMapRef<FCombatFieldPS> Pixel(Shaders);
        Pipeline.BoundShaderState.VertexDeclarationRHI = GSimpleElementVertexDeclaration.VertexDeclarationRHI;
        Pipeline.BoundShaderState.VertexShaderRHI = Vertex.GetVertexShader();
        Pipeline.BoundShaderState.PixelShaderRHI = Pixel.GetPixelShader();
        Pipeline.BlendState = TStaticBlendState<CW_RGBA, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha,
            BO_Add, BF_Zero, BF_InverseSourceAlpha>::GetRHI();
        SetGraphicsPipelineState(Commands, Pipeline, 0);
        SetShaderParametersLegacyVS(Commands, Vertex, Transform);
        FCombatFieldPS::FParameters Parameters;
        Parameters.Art = Art->TextureRHI;
        Parameters.ArtSampler = Art->SamplerStateRHI;
        Parameters.Boundary = Mask.TextureRHI;
        Parameters.BoundarySampler = Mask.SamplerStateRHI;
        Parameters.ScreenToMask = ScreenToMask;
        SetShaderParameters(Commands, Pixel, Pixel.GetPixelShader(), Parameters);
    }
private:
    const FTexture& Mask;
    FVector4f ScreenToMask;
};
}

TRefCountPtr<FBatchedElementParameters> Skirmball::MakeCombatFieldBatch(UCanvas& Canvas, UTexture2D& Boundary,
    FLinearColor ScreenToMask)
{
    if (!Canvas.Canvas || !Boundary.GetResource() || Canvas.Canvas->GetFeatureLevel() < ERHIFeatureLevel::SM5) { return {}; }
    return new FCombatFieldParameters(*Boundary.GetResource(), ScreenToMask);
}

void Skirmball::DrawCombatQuad(UCanvas& Canvas, FBatchedElementParameters& Parameters, const FTexture& Art,
    const FVector2D (&Positions)[4], const FVector2D (&Texels)[4], FLinearColor Tint)
{
    auto* Batch = Canvas.Canvas->GetBatchedElements(FCanvas::ET_Triangle, &Parameters, &Art, SE_BLEND_Translucent);
    // Match the material triangle renderer's packed vertex colour and half-precision atlas coordinates.
    const FLinearColor Ink = Tint.ToFColorSRGB().ReinterpretAsLinear();
    const FHitProxyId Hit = Canvas.Canvas->GetHitProxyId();
    Batch->ReserveVertices(4);
    int32 Vertex[4];
    for (int I = 0; I < 4; ++I)
    {
        const FVector2f UV = FVector2DHalf(FVector2f(Texels[I]));
        Vertex[I] = Batch->AddVertexf(FVector4f(Positions[I].X, Positions[I].Y, 0, 1), UV, Ink, Hit);
    }
    Batch->AddTriangleExtensive(Vertex[1], Vertex[0], Vertex[2], &Parameters, &Art, SE_BLEND_Translucent);
    Batch->AddTriangleExtensive(Vertex[1], Vertex[2], Vertex[3], &Parameters, &Art, SE_BLEND_Translucent);
}
