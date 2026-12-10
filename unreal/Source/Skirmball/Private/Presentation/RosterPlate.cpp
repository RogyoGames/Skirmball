#include "RosterPlate.h"
#include <array>
#include "BatchedElements.h"
#include "Engine/Canvas.h"
#include "GlobalRenderResources.h"
#include "RenderUtils.h"
#include "CanvasTypes.h"

namespace Skirmball
{
void DrawRosterPlate(UCanvas& Target, float X, float Y, float Width, float Height, float Radius, FLinearColor Color, float Stroke)
{
    if (!Target.Canvas || Width <= 0.f || Height <= 0.f) { return; }
    Radius = FMath::Clamp(Radius, 0.f, FMath::Min(Width, Height) * .5f);
    constexpr int Steps = 4;
    constexpr int Rim = 4 * (Steps + 1);
    // The white mesh shares the regular canvas batch. The outer half pixel supplies edge coverage at HUD scale.
    static const auto Normals = []
    {
        std::array<FVector2f, Rim> Points;
        for (int Corner = 0; Corner < 4; ++Corner)
        {
            for (int I = 0; I <= Steps; ++I)
            {
                const float Angle = (.5f * UE_PI) * (Corner - 2.f + float(I) / Steps);
                FMath::SinCos(&Points[Corner * (Steps + 1) + I].Y, &Points[Corner * (Steps + 1) + I].X, Angle);
            }
        }
        return Points;
    }();
    const FVector2f Corners[] = {{X + Radius, Y + Radius}, {X + Width - Radius, Y + Radius},
        {X + Width - Radius, Y + Height - Radius}, {X + Radius, Y + Height - Radius}};
    auto* Batch = Target.Canvas->GetBatchedElements(FCanvas::ET_Triangle, nullptr, GWhiteTexture, SE_BLEND_Translucent);
    const bool Hollow = Stroke > 0.f && Stroke < Radius;
    const float Fringe = Hollow ? FMath::Min(.5f, Stroke * .5f) : .5f;
    Batch->ReserveVertices(Hollow ? 4 * Rim : 1 + 2 * Rim);
    Batch->ReserveTriangles((Hollow ? 6 : 3) * Rim, GWhiteTexture, SE_BLEND_Translucent);
    const auto Hit = Target.Canvas->GetHitProxyId();
    const auto Vertex = [&](FVector2f Position, FLinearColor Ink)
    {
        return Batch->AddVertexf(FVector4f(Position.X, Position.Y, 0, 1), FVector2f::ZeroVector, Ink, Hit);
    };
    const int Centre = Hollow ? INDEX_NONE : Vertex({X + Width * .5f, Y + Height * .5f}, Color);
    FLinearColor Transparent = Color;
    Transparent.A = 0;
    int Inner[Rim], Outer[Rim], Lip[Rim], Hole[Rim];
    for (int I = 0; I < Rim; ++I)
    {
        const auto At = Corners[I / (Steps + 1)];
        Inner[I] = Vertex(At + Normals[I] * FMath::Max(0.f, Radius - Fringe), Color);
        Outer[I] = Vertex(At + Normals[I] * (Radius + Fringe), Transparent);
        if (Hollow)
        {
            Lip[I] = Vertex(At + Normals[I] * (Radius - Stroke + Fringe), Color);
            Hole[I] = Vertex(At + Normals[I] * FMath::Max(0.f, Radius - Stroke - Fringe), Transparent);
        }
    }
    for (int I = 0; I < Rim; ++I)
    {
        const int Next = (I + 1) % Rim;
        if (Hollow)
        {
            Batch->AddTriangle(Lip[I], Inner[I], Inner[Next], GWhiteTexture, SE_BLEND_Translucent);
            Batch->AddTriangle(Lip[I], Inner[Next], Lip[Next], GWhiteTexture, SE_BLEND_Translucent);
            Batch->AddTriangle(Hole[I], Lip[I], Lip[Next], GWhiteTexture, SE_BLEND_Translucent);
            Batch->AddTriangle(Hole[I], Lip[Next], Hole[Next], GWhiteTexture, SE_BLEND_Translucent);
        }
        else { Batch->AddTriangle(Centre, Inner[I], Inner[Next], GWhiteTexture, SE_BLEND_Translucent); }
        Batch->AddTriangle(Inner[I], Outer[I], Outer[Next], GWhiteTexture, SE_BLEND_Translucent);
        Batch->AddTriangle(Inner[I], Outer[Next], Inner[Next], GWhiteTexture, SE_BLEND_Translucent);
    }
}
}
