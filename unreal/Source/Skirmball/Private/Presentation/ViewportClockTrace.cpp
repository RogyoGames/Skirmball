#include "ViewportClockTrace.h"

#if PLATFORM_WINDOWS && !UE_SERVER && !UE_BUILD_SHIPPING
#include "Framework/Application/SlateApplication.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeLock.h"
#include "Rendering/SlateRenderer.h"

namespace
{
DECLARE_MULTICAST_DELEGATE_TwoParams(FHistogramSample, double, double);
FHistogramSample HistogramSamples;

int64 Counter100ns()
{
    return FMath::RoundToInt64(double(FPlatformTime::Cycles64()) * FPlatformTime::GetSecondsPerCycle64() * 1.e7);
}
}

struct FViewportClockTrace::FBuffer
{
    struct FPoint { int64 Counter; uint64 Frame; double AppTime; double ChartTime = 0.; };
    TArray<FPoint> Engine, Histogram, Present;
    FCriticalSection RenderAccess;
};

FViewportClockTrace::~FViewportClockTrace() { Unbind(); }

void FViewportClockTrace::SampleHistogram(double SlateTime, double FrameTime)
{
    HistogramSamples.Broadcast(SlateTime, FrameTime);
}

void FViewportClockTrace::Start(const TSharedRef<SWindow>& Window, double Seconds)
{
    if (Buffer) { return; }
    Renderer = FSlateApplication::Get().GetRenderer();
    if (!Renderer) { return; }
    Buffer = MakeShared<FBuffer, ESPMode::ThreadSafe>();
    const int32 Capacity = FMath::CeilToInt(Seconds * 320.) + 256;
    Buffer->Engine.Reserve(Capacity);
    Buffer->Histogram.Reserve(Capacity);
    Buffer->Present.Reserve(Capacity);
    BeginFrame = FCoreDelegates::OnBeginFrame.AddLambda([Data = Buffer]() {
        Data->Engine.Add({Counter100ns(), GFrameCounter, 0.});
    });
    HistogramTick = HistogramSamples.AddLambda([Data = Buffer](double Time, double ChartTime) {
        Data->Histogram.Add({Counter100ns(), GFrameCounter, Time, ChartTime});
    });
    BeforePresent = Renderer->OnBackBufferReadyToPresent().AddLambda([Data = Buffer, Target = &Window.Get()](SWindow& Painted, ISlateViewportProvider&) {
        if (&Painted == Target)
        {
            FScopeLock Guard(&Data->RenderAccess);
            Data->Present.Add({Counter100ns(), GFrameNumberRenderThread, 0.});
        }
    });
}

void FViewportClockTrace::Unbind()
{
    if (!Buffer) { return; }
    FCoreDelegates::OnBeginFrame.Remove(BeginFrame);
    HistogramSamples.Remove(HistogramTick);
    if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer() == Renderer)
    {
        Renderer->OnBackBufferReadyToPresent().Remove(BeforePresent);
    }
    Renderer = nullptr;
}

void FViewportClockTrace::Finish(const FString& Path)
{
    if (!Buffer) { return; }
    Unbind();
    FString Csv = TEXT("source,qpc_100ns,frame,slate_s,chart_s\n");
    const auto Append = [&](const TCHAR* Name, const TArray<FBuffer::FPoint>& Points) {
        for (const auto& Point : Points)
        {
            Csv.Appendf(TEXT("%s,%lld,%llu,%.9f,%.9f\n"), Name, Point.Counter, Point.Frame, Point.AppTime, Point.ChartTime);
        }
    };
    Append(TEXT("engine"), Buffer->Engine);
    Append(TEXT("histogram"), Buffer->Histogram);
    {
        FScopeLock Guard(&Buffer->RenderAccess);
        Append(TEXT("before_present"), Buffer->Present);
    }
    Buffer.Reset();
    if (!FFileHelper::SaveStringToFile(Csv, *Path))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot save the viewport clock trace to %s"), *Path);
    }
}
#endif
