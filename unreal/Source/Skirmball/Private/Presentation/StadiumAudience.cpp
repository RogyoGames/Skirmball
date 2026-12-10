#include "StadiumAudience.h"
#include "Misc/Paths.h"
#include "../Match/SportCourt.h"
#include "TextureResource.h"
#include "StadiumLight.h"
#include "../Network/MatchState.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "UObject/GCObject.h"

namespace
{
struct FSeat
{
    float X, Y, Angle, Scale;
    int Appearance;
};
#include "AudienceSeats.inl"

int SpectatorPose(const float *Stage, const FSeat &Seat, float Seed)
{
    const float Clock = Stage[72];
    const float Beat = FMath::Frac(Clock * (.14f + .025f * Seed) + Seed);
    int Pose = Beat > .68f && Beat < .87f ? 1 : 0;
    if (Seed > .78f && Beat > .84f && Beat < .95f)
    {
        Pose = 2;
    }
    for (int I = 0; I < FMath::Clamp(int(Stage[74]), 0, 16); ++I)
    {
        const float *Voice = Stage + 80 + I * 16;
        if (int(Voice[0]) != 4 || Voice[7] < Seed * .8f)
        {
            continue;
        }
        const float Behind =
            Voice[3] - FMath::Sqrt(FMath::Square(Voice[1] - Seat.X) + FMath::Square(Voice[2] - Seat.Y));
        const float Speed = Voice[3] / FMath::Max(.01f, Voice[12]);
        if (Behind > 0 && Behind < Voice[11] * Speed)
        {
            Pose = Behind < Speed * .18f ? 2 : 3;
        }
    }
    return Pose;
}
}

void FStadiumAudience::Load()
{
#if PLATFORM_WINDOWS && !UE_SERVER
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    Sheet = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Spectators.png"));
    if (!Library.Load(TEXT("StadiumShow.dll")))
    {
        UE_LOG(LogTemp, Error, TEXT("Stadium show library unavailable"));
        return;
    }
    auto Create =
        reinterpret_cast<void *(*)(const char *)>(Library.Export(TEXT("IlsCreateShow")));
    auto Frame = reinterpret_cast<float *(*)(void *)>(Library.Export(TEXT("IlsStageFrame")));
    Advance = reinterpret_cast<int (*)(void *)>(Library.Export(TEXT("IlsAdvanceShow")));
    Destroy = reinterpret_cast<void (*)(void *)>(Library.Export(TEXT("IlsDestroyShow")));
    TArray<uint8> Source;
    if (!Create || !Frame || !Advance || !Destroy ||
        !FFileHelper::LoadFileToArray(Source, *(Root / TEXT("ShowPlayback.txt"))))
    {
        return;
    }
    constexpr ANSICHAR SportProfile[] = "globalThis.sportCourt = true;\n";
    TArray<uint8> Program;
    Program.Reserve(sizeof(SportProfile) + Source.Num());
    Program.Append(reinterpret_cast<const uint8*>(SportProfile), sizeof(SportProfile) - 1);
    Program.Append(Source);
    Program.Add(0);
    Show = Create(reinterpret_cast<const char *>(Program.GetData()));
    if (Show)
    {
        Buffer = Frame(Show);
        Buffer[8] = Perimeter;
    }
#endif
}

FStadiumAudience::~FStadiumAudience()
{
    if (Show)
    {
        Destroy(Show);
    }
}

void FStadiumAudience::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObject(Sheet);
}

const float* FStadiumAudience::AdvanceCues(const FMatchFrame& Match, FVector2D Ball, float Delta, float& SampleSeconds)
{
    if (!Buffer) { return nullptr; }
    Accumulated += Delta;
    const bool Goal = Match.LastScorer >= 0 && (Match.LastGoal != LastGoal || Match.LastScorer != LastScorer);
    constexpr double Interval = 1.0 / 120.0;
    const int32 Steps = FMath::FloorToInt(Accumulated / Interval);
    if (Goal || Steps > 0)
    {
        LastGoal = Match.LastGoal;
        LastScorer = Match.LastScorer;
        const double Elapsed = Goal ? Accumulated : Steps * Interval;
        SampleSeconds = static_cast<float>(Elapsed);
        Buffer[0] = SampleSeconds;
        Buffer[1] = 0.f;
        Buffer[2] = Ball.X;
        Buffer[3] = Ball.Y;
        const float GoalPlane = Skirmball::FSportCourt::GoalLine() + .37f;
        Buffer[6] = Match.LastScorer < 0 ? 0.f : Match.LastScorer == 0 ? GoalPlane : -GoalPlane;
        Buffer[7] = Match.GoalY * .01f;
        Accumulated -= Elapsed;
        return Advance(Show) ? Buffer+12 : nullptr;
    }
    return nullptr;
}

void FStadiumAudience::Draw(UCanvas& Canvas,FStadiumLight& Light,FVector2D Center,float Scale)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_DrawAudience);
    if (!Buffer || !Sheet || !Sheet->GetResource()) { return; }
    FCanvasTriangleItem Batch(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector,
                              Sheet->GetResource());
    Batch.BlendMode = SE_BLEND_Translucent;
    Batch.TriangleList.Reset();
    for (int I = 0; I < UE_ARRAY_COUNT(Seats); ++I)
    {
        const auto &Seat = Seats[I];
        const FVector2D At = Center + FVector2D(Seat.X, -Seat.Y) * Scale;
        const float Radius = 16.f * Seat.Scale / 9.f * Scale;
        if (At.X < -Radius || At.X > Canvas.SizeX + Radius || At.Y < -Radius || At.Y > Canvas.SizeY + Radius)
        {
            continue;
        }
        const int Frame = 16 * SpectatorPose(Buffer + 12, Seat, FMath::Frac(I * .61803399f)) + Seat.Appearance;
        float Sin = 0, Cos = 1;
        FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(-Seat.Angle));
        FVector2D Points[4], UV[4];
        for (int J = 0; J < 4; ++J)
        {
            const int X = J % 2, Y = J / 2;
            const double DX = (X - .5) * Radius, DY = (Y - .5 + .35 / 16.) * Radius;
            Points[J] = At + FVector2D(Cos * DX - Sin * DY, Sin * DX + Cos * DY);
            UV[J] = FVector2D(Frame % 8 + X, Frame / 8 + Y) / 8.;
        }
        auto Triangle = [&](int A, int B, int C) {
            auto &Tri = Batch.TriangleList.AddDefaulted_GetRef();
            Tri.V0_Pos = Points[A];
            Tri.V1_Pos = Points[B];
            Tri.V2_Pos = Points[C];
            Tri.V0_UV = UV[A];
            Tri.V1_UV = UV[B];
            Tri.V2_UV = UV[C];
            Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = FLinearColor::White;
        };
        Triangle(0, 1, 2);
        Triangle(2, 1, 3);
    }
    if (!Batch.TriangleList.IsEmpty())
    {
        Batch.MaterialRenderProxy = Light.Audience(*Sheet, Center, Scale);
        Canvas.DrawItem(Batch);
    }
}
