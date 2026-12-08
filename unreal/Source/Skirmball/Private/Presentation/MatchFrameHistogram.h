#pragma once

#if !UE_SERVER
#include "FrameTimeHistory.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SLeafWidget.h"

class SMatchFrameHistogram final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMatchFrameHistogram) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&);
    void ResumeSampling();
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    void Tick(const FGeometry&, double CurrentTime, float DeltaTime) override;
    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
                  int32 Layer, const FWidgetStyle&, bool) const override;

private:
    Skirmball::FFrameTimeHistory History;
    double PreviousTime = 0.;
    double SinceRedraw = 0.;
    std::array<float, Skirmball::FFrameTimeHistory::ColumnCount> Bars {};
    FString RateText = TEXT("-- AVG FPS");
    FString PeakText = TEXT("PEAK -- ms");
    FSlateRoundedBoxBrush Background {FLinearColor::White, 8.f};
};
#endif
