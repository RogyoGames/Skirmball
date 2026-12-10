#include "StadiumSprite.h"
#include "BatchedElements.h"
#include "CanvasItem.h"
#include "Math/RotationMatrix.h"
#include "Math/TranslationMatrix.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GlobalShader.h"
#include "Modules/ModuleManager.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "ShaderParameterStruct.h"
#include "ShaderParameterUtils.h"
#include "SimpleElementShaders.h"
#include "TextureResource.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, SkirmballRendering)

namespace
{
class FStadiumSpriteVS final : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FStadiumSpriteVS);
    SHADER_USE_PARAMETER_STRUCT(FStadiumSpriteVS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER(FMatrix44f, CanvasToClip)
    END_SHADER_PARAMETER_STRUCT()
public:
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
IMPLEMENT_GLOBAL_SHADER(FStadiumSpriteVS, "/Project/Private/StadiumSprite.usf", "MainVS", SF_Vertex);

class FStadiumSpritePS final : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FStadiumSpritePS);
    SHADER_USE_PARAMETER_STRUCT(FStadiumSpritePS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_TEXTURE(Texture2D, Art)
        SHADER_PARAMETER_SAMPLER(SamplerState, ArtSampler)
        SHADER_PARAMETER_TEXTURE(Texture2D, Stage)
        SHADER_PARAMETER_TEXTURE(Texture2D, Field)
        SHADER_PARAMETER_SAMPLER(SamplerState, FieldSampler)
        SHADER_PARAMETER_TEXTURE(Texture2D, Boundary)
        SHADER_PARAMETER_SAMPLER(SamplerState, BoundarySampler)
        SHADER_PARAMETER_TEXTURE(Texture2D, Circuits)
        SHADER_PARAMETER_SAMPLER(SamplerState, CircuitsSampler)
        SHADER_PARAMETER_TEXTURE(Texture2D, Fixtures)
        SHADER_PARAMETER_SAMPLER(SamplerState, FixturesSampler)
        SHADER_PARAMETER(float, CentreRadius)
        SHADER_PARAMETER(FVector4f, WorldRect)
        SHADER_PARAMETER(FVector4f, CueData)
        SHADER_PARAMETER(FVector4f, TeamColor)
        SHADER_PARAMETER(float, Mode)
    END_SHADER_PARAMETER_STRUCT()
public:
    class FSportSurface : SHADER_PERMUTATION_BOOL("SPORT_SURFACE");
    using FPermutationDomain = TShaderPermutationDomain<FSportSurface>;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

IMPLEMENT_GLOBAL_SHADER(FStadiumSpritePS, "/Project/Private/StadiumSprite.usf", "MainPS", SF_Pixel);

class FStadiumSpriteParameters final : public FBatchedElementParameters
{
public:
    FStadiumSpriteParameters(const FTexture& InCues, const FTexture& InField, const FTexture& InBoundary,
        const Skirmball::FStadiumSpriteLighting& InLighting, const Skirmball::FStadiumSurfaceMaps* Surface)
        : Cues(InCues), Field(InField), Boundary(InBoundary), Lighting(InLighting),
          Circuits(Surface ? Surface->Circuits->GetResource() : nullptr),
          Fixtures(Surface ? Surface->Fixtures->GetResource() : nullptr) {}

    void BindShaders(FRHICommandList& Commands, FGraphicsPipelineStateInitializer& Pipeline,
        ERHIFeatureLevel::Type FeatureLevel, const FMatrix& Transform, float, const FMatrix&, const FTexture* Art) override
    {
        const auto* Shaders = GetGlobalShaderMap(FeatureLevel);
        TShaderMapRef<FStadiumSpriteVS> Vertex(Shaders);
        FStadiumSpritePS::FPermutationDomain Permutation;
        Permutation.Set<FStadiumSpritePS::FSportSurface>(Circuits != nullptr);
        TShaderMapRef<FStadiumSpritePS> Pixel(Shaders, Permutation);
        Pipeline.BoundShaderState.VertexDeclarationRHI = GSimpleElementVertexDeclaration.VertexDeclarationRHI;
        Pipeline.BoundShaderState.VertexShaderRHI = Vertex.GetVertexShader();
        Pipeline.BoundShaderState.PixelShaderRHI = Pixel.GetPixelShader();
        Pipeline.BlendState = TStaticBlendState<CW_RGBA, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha,
            BO_Add, BF_Zero, BF_InverseSourceAlpha>::GetRHI();
        SetGraphicsPipelineState(Commands, Pipeline, 0);
        FStadiumSpriteVS::FParameters Projection;
        Projection.CanvasToClip = FMatrix44f(Transform);
        SetShaderParameters(Commands, Vertex, Vertex.GetVertexShader(), Projection);
        FStadiumSpritePS::FParameters Parameters{};
        Parameters.Art = Art->TextureRHI;
        Parameters.ArtSampler = Art->SamplerStateRHI;
        Parameters.Stage = Cues.TextureRHI;
        Parameters.Field = Field.TextureRHI;
        Parameters.FieldSampler = Field.SamplerStateRHI;
        Parameters.Boundary = Boundary.TextureRHI;
        Parameters.BoundarySampler = Boundary.SamplerStateRHI;
        if (Circuits)
        {
            Parameters.Circuits = Circuits->TextureRHI;
            Parameters.CircuitsSampler = Circuits->SamplerStateRHI;
            Parameters.Fixtures = Fixtures->TextureRHI;
            Parameters.FixturesSampler = Fixtures->SamplerStateRHI;
        }
        Parameters.CentreRadius = Lighting.CentreRadius;
        Parameters.WorldRect = FVector4f(Lighting.WorldRect);
        Parameters.CueData = FVector4f(Lighting.CueData);
        Parameters.TeamColor = FVector4f(Lighting.TeamColor);
        Parameters.Mode = Lighting.Mode;
        SetShaderParameters(Commands, Pixel, Pixel.GetPixelShader(), Parameters);
    }
private:
    const FTexture& Cues;
    const FTexture& Field;
    const FTexture& Boundary;
    Skirmball::FStadiumSpriteLighting Lighting;
    const FTexture* Circuits;
    const FTexture* Fixtures;
};

void DrawTile(FCanvas& Canvas, const FTexture& Art, FBatchedElementParameters& Parameters,
    FVector2f Origin, FVector2f Extent, FVector2f UV0, FVector2f UV1)
{
    // Match the material tile's float geometry, interpolation origin and index order.
    auto* Batch = Canvas.GetBatchedElements(FCanvas::ET_Triangle, &Parameters, &Art, SE_BLEND_Translucent);
    Batch->ReserveVertices(4);
    const auto Hit = Canvas.GetHitProxyId();
    const auto End = Origin + Extent;
    const auto Vertex = [&](float X, float Y, float U, float V) {
        return Batch->AddVertexf(FVector4f(X, Y, 0.f, 1.f), FVector2f(U, V), FLinearColor::White, Hit);
    };
    const int32 TopRight = Vertex(End.X, Origin.Y, UV1.X, UV0.Y);
    const int32 TopLeft = Vertex(Origin.X, Origin.Y, UV0.X, UV0.Y);
    const int32 BottomRight = Vertex(End.X, End.Y, UV1.X, UV1.Y);
    const int32 BottomLeft = Vertex(Origin.X, End.Y, UV0.X, UV1.Y);
    Batch->AddTriangleExtensive(TopRight, TopLeft, BottomRight, &Parameters, &Art, SE_BLEND_Translucent);
    Batch->AddTriangleExtensive(BottomRight, TopLeft, BottomLeft, &Parameters, &Art, SE_BLEND_Translucent);
}

class FStadiumTile final : public FCanvasTileItem
{
public:
    using FCanvasTileItem::FCanvasTileItem;

    void Draw(FCanvas* Canvas) override
    {
        const bool bRotated = !Rotation.IsZero();
        if (bRotated)
        {
            // Material tiles rotate about their pivot in double precision before projecting float vertices.
            const FVector Pivot(Size.X * PivotPoint.X, Size.Y * PivotPoint.Y, 0.);
            const FVector Origin(Position.X, Position.Y, 0.);
            const FMatrix AroundPivot = FTranslationMatrix(-Pivot) * FRotationMatrix(Rotation) * FTranslationMatrix(Pivot);
            Canvas->PushRelativeTransform(FTranslationMatrix(-Origin) * AroundPivot * FTranslationMatrix(Origin));
        }
        DrawTile(*Canvas, *Texture, *BatchedElementParameters, FVector2f(Position), FVector2f(Size), FVector2f(UV0), FVector2f(UV1));
        if (bRotated) { Canvas->PopTransform(); }
    }
};
}

bool Skirmball::DrawStadiumSprite(UCanvas& Canvas, UTexture2D& Art, UTexture2D& Cues,
    UTexture2D& Field, UTexture2D* Boundary, FVector2D Corner, FVector2D Size,
    const FStadiumSpriteLighting& Lighting, bool FlipY, float Yaw, float UVInset, const FStadiumSurfaceMaps* Surface)
{
    if (!Canvas.Canvas || Canvas.Canvas->GetFeatureLevel() < ERHIFeatureLevel::SM5 ||
        !Art.GetResource() || !Cues.GetResource() || !Field.GetResource() || (Boundary && !Boundary->GetResource()) || Size.X <= 0. || Size.Y <= 0.) { return false; }
    if (Surface && (!Surface->Circuits || !Surface->Circuits->GetResource() || !Surface->Fixtures || !Surface->Fixtures->GetResource())) { return false; }
    const TRefCountPtr<FStadiumSpriteParameters> Parameters =
        new FStadiumSpriteParameters(*Cues.GetResource(), *Field.GetResource(),
            Boundary ? *Boundary->GetResource() : *Field.GetResource(), Lighting, Surface);
    const float EndUV = 1.f - UVInset;
    const FVector2D UV0(UVInset, FlipY ? EndUV : UVInset), UV1(EndUV, FlipY ? UVInset : EndUV);
    FStadiumTile Tile(Corner, Art.GetResource(), Size, UV0, UV1, FLinearColor::White);
    Tile.Rotation.Yaw = Yaw;
    Tile.PivotPoint = FVector2D(.5, .5);
    Tile.BatchedElementParameters = Parameters.GetReference();
    Canvas.DrawItem(Tile);
    return true;
}
