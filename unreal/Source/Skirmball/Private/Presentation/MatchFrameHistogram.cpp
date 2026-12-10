#include "MatchFrameHistogram.h"
#include "ViewportClockTrace.h"

#if !UE_SERVER
#include "Fonts/FontMeasure.h"
#include "Misc/CoreDelegates.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
constexpr float TargetMs = 1000.f / 120.f;
constexpr float SixtyFpsMs = 1000.f / 60.f;
constexpr float MaximumMs = 100.f;
constexpr float PlotWidth = 280.f;
constexpr float PlotHeight = 124.f;
constexpr float PlotLeft = 48.f;
constexpr float PlotBottom = 178.f;

const FColor Fast(93, 218, 172);
const FColor Slow(255, 197, 87);
const FColor Stall(255, 103, 113);
const FColor Accent(255, 209, 232);
const FColor Muted(224, 184, 207);
}

void SMatchFrameHistogram::Construct(const FArguments&)
{
    SetCanTick(true);
    SetVisibility(EVisibility::HitTestInvisible);
}

SMatchFrameHistogram::~SMatchFrameHistogram()
{
    SetSampling(false);
}

void SMatchFrameHistogram::SetSampling(bool bEnabled)
{
    if (bEnabled == FrameStartHandle.IsValid()) { return; }
    PreviousTime = 0.;
    if (bEnabled)
    {
        FrameStartHandle = FCoreDelegates::OnBeginFrame.AddSP(this, &SMatchFrameHistogram::SampleEngineFrame);
    }
    else
    {
        FCoreDelegates::OnBeginFrame.Remove(FrameStartHandle);
        FrameStartHandle.Reset();
    }
}

void SMatchFrameHistogram::Tick(const FGeometry&, double CurrentTime, float)
{
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    FViewportClockTrace::SampleHistogram(CurrentTime, PreviousTime);
#endif
}

void SMatchFrameHistogram::SampleEngineFrame()
{
    // Match the reference game loop sample. Slate can paint earlier or later inside the same engine frame.
    const double CurrentTime = FPlatformTime::Seconds();
    const double Seconds = CurrentTime - PreviousTime;
    const bool bHasPrevious = PreviousTime > 0.;
    PreviousTime = CurrentTime;
    if (!bHasPrevious || Seconds <= 0.) { return; }

    const bool bUpdateText = History.Record(Seconds);
    if (bUpdateText)
    {
        RateText = FString::Printf(TEXT("%d FPS / %d AVG"), FMath::RoundToInt(1. / FMath::Max(.0001, Seconds)),
                                   FMath::RoundToInt(History.AverageFps()));
        PeakText = FString::Printf(TEXT("PEAK %.1f ms"), History.PeakMilliseconds());
    }
    SinceRedraw += Seconds;
    if (SinceRedraw >= .1)
    {
        SinceRedraw = 0.;
        PaintedPeakMs = 0.f;
        for (int I = 0; I < History.ColumnCount; ++I)
        {
            Bars[I] = static_cast<float>(History.ColumnMilliseconds(I));
            PaintedPeakMs = FMath::Max(PaintedPeakMs, Bars[I]);
        }
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    else if (bUpdateText)
    {
        Invalidate(EInvalidateWidgetReason::Paint);
    }
}

int32 SMatchFrameHistogram::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
                                    FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const
{
    // Unity's canvas scaler blends the logarithms of the width and height ratios equally.
    const FVector2D View = Geometry.GetLocalSize();
    const float Scale = FMath::Sqrt(static_cast<float>((View.X / 1600.) * (View.Y / 900.)));
    if (Scale <= 0.f) { return Layer; }
    const FGeometry Panel = Geometry.MakeChild(FVector2f(340, 204), FSlateLayoutTransform(Scale, FVector2f(16, 96) * Scale));
    constexpr auto Effect = ESlateDrawEffect::None;
    FSlateDrawElement::MakeBox(Out, Layer, Panel.ToPaintGeometry(), &Background, Effect, FLinearColor(FColor(97, 43, 74, 245)));
    const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    const auto Box = [&](float X, float Y, float W, float H, const FColor& Color, int32 Z)
    {
        const auto Area = Panel.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y)));
        FSlateDrawElement::MakeBox(Out, Z, Area, White, Effect, FLinearColor(Color));
    };
    constexpr float ColumnWidth = PlotWidth / Skirmball::FFrameTimeHistory::ColumnCount;
    for (int I = 0; I < History.ColumnCount; ++I)
    {
        const float Ms = Bars[I];
        if (Ms <= 0.f) { continue; }
        const float Height = FMath::Max(1.f, PlotHeight * FMath::Min(Ms / MaximumMs, 1.f));
        const FColor& Color = Ms > SixtyFpsMs ? Stall : Ms > TargetMs ? Slow : Fast;
        Box(PlotLeft + I * ColumnWidth, PlotBottom - Height, ColumnWidth, Height, Color, Layer + 1);
    }
    struct FAxis { const TCHAR* Label; float Ms; FColor Guide; };
    static const FAxis Axes[] = {
        {TEXT("100+ ms"), MaximumMs, FColor(206, 220, 225, 70)}, {TEXT("50"), 50.f, FColor(206, 220, 225, 50)},
        {TEXT("16.7"), SixtyFpsMs, FColor(255, 197, 87, 130)}, {TEXT("8.3"), TargetMs, FColor(93, 218, 172, 130)}
    };
    const auto& Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const auto Label = [&](const FString& Text, float Pixels, float X, float CenterY, bool Right, const FColor& Color)
    {
        const auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Pixels * .75f);
        const FVector2D Size = Measure->Measure(Text, Font);
        const FVector2f TopLeft(Right ? X - static_cast<float>(Size.X) : X, CenterY - static_cast<float>(Size.Y) * .5f);
        FSlateDrawElement::MakeText(Out, Layer + 3, Panel.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(TopLeft)),
                                    Text, Font, Effect, FLinearColor(Color));
    };
    for (const FAxis& Axis : Axes)
    {
        const float Y = PlotBottom - PlotHeight * Axis.Ms / MaximumMs;
        Box(PlotLeft, Y, PlotWidth, 1.f, Axis.Guide, Layer + 2);
        Label(Axis.Label, 10, 42, Y, true, Muted);
    }
    Label(TEXT("DEBUG · PERFORMANCE"), 11, 12, 12, false, Accent);
    Label(TEXT("Ctrl + D"), 11, 328, 12, true, Accent);
    Label(RateText, 16, 12, 36, false, FColor::White);
    Label(PeakText, 13, 328, 36, true, FColor::White);
    Label(TEXT("-10 s"), 11, PlotLeft, 190, false, Muted);
    Label(TEXT("now"), 11, 328, 190, true, Muted);
    return Layer + 3;
}
#endif
