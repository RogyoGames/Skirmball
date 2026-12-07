#include "MatchDebugOverlay.h"
#include "../Network/MatchController.h"
#if !UE_SERVER
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
class SMatchFrameGraph final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMatchFrameGraph) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetCanTick(true); }
    FVector2D ComputeDesiredSize(float) const override { return {362,171}; }
    void Tick(const FGeometry&, double Now, float Delta) override
    {
        if (Delta <= 0.f) { return; }
        // A 50 ms column stores the peak at any rendering rate. The numeric mean uses every interval.
        const int64 Bucket = FMath::FloorToInt64(Now * 20.);
        auto& Bin = Bins[Bucket % UE_ARRAY_COUNT(Bins)];
        if (Bin.Bucket != Bucket) { Bin = {Bucket,0,0,0}; }
        ++Bin.Frames;
        Bin.Duration += Delta;
        Bin.Peak = FMath::Max(Bin.Peak, Delta * 1000.f);
        if (Now - LastLabel < .15) { return; }
        LastLabel = Now;
        double Seconds = 0;
        int SampledFrames = 0;
        float Peak = 0;
        Points.Reset();
        for (int I = 0; I < UE_ARRAY_COUNT(Bins); ++I)
        {
            const int64 Id = Bucket - UE_ARRAY_COUNT(Bins) + I + 1;
            if (Id < 0) { continue; }
            const auto& Previous = Bins[Id % UE_ARRAY_COUNT(Bins)];
            if (Previous.Bucket != Id) { continue; }
            Seconds += Previous.Duration;
            SampledFrames += Previous.Frames;
            Peak = FMath::Max(Peak,Previous.Peak);
            Points.Emplace(16.f + 1.65f * I, 153.f - 2.f * FMath::Min(Previous.Peak,58.f));
        }
        Summary = FString::Printf(TEXT("%d FPS / %d AVG      PEAK %.1f ms"),FMath::RoundToInt(1.f/Delta),
            FMath::RoundToInt(SampledFrames / Seconds),Peak);
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle&, bool) const override
    {
        FSlateDrawElement::MakeBox(Out,Layer,Geometry.ToPaintGeometry(),FCoreStyle::Get().GetBrush("WhiteBrush"),
            ESlateDrawEffect::None,FLinearColor(.025f,.055f,.06f,.94f));
        const auto Font = FCoreStyle::GetDefaultFontStyle("Bold",12);
        FSlateDrawElement::MakeText(Out,Layer+1,Geometry.ToPaintGeometry(FVector2f(340,22),FSlateLayoutTransform(FVector2f(12,7))),
            Summary,Font,ESlateDrawEffect::None,FLinearColor::White);
        if (Points.Num()>1) { FSlateDrawElement::MakeLines(Out,Layer+1,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,FLinearColor(.3f,.9f,.76f),true); }
        return Layer+1;
    }
private:
    struct FBin { int64 Bucket=-1; int Frames=0; double Duration=0; float Peak=0; };
    FBin Bins[200];
    TArray<FVector2f> Points;
    FString Summary;
    double LastLabel=0;
};
}
#endif

void FMatchDebugOverlay::Toggle(AMatchController& Owner, bool bPerformance)
{
#if !UE_SERVER
    auto* Player = Owner.GetLocalPlayer();
    if (!Player || !Player->ViewportClient) { return; }
    auto& Current = bPerformance ? Performance : Help;
    if (Current)
    {
        Player->ViewportClient->RemoveViewportWidgetForPlayer(Player,Current.ToSharedRef());
        Current.Reset();
        return;
    }
    if (bPerformance)
    {
        Current = SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(12)
            .Visibility(EVisibility::HitTestInvisible)[SNew(SMatchFrameGraph)];
    }
    else
    {
        Current = SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(12,45,0,0)).Visibility(EVisibility::HitTestInvisible)
        [ SNew(SBorder).Padding(12).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.02f,.06f,.07f,.97f))
            [ SNew(STextBlock).ColorAndOpacity(FLinearColor::White).Text(FText::FromString(TEXT("COMMANDES\nStick gauche · déplacer et orienter un lancer chargé\n× passe · △ profondeur / défense · □ tir au but / couvert\n○ dash · R3 dégagement · croix directionnelle partenaire\nL2 viser / activer · R2 capacité · L1/R1 équipement\nZQSD / flèches · Maj marche · IJKL ou souris visée\nX passe · T profondeur · F tir/couvert · G dégagement\nEspace dash · C capacité · B/N équipement · Échap préparation"))) ] ];
    }
    Player->ViewportClient->AddViewportWidgetForPlayer(Player,Current.ToSharedRef(),100);
#endif
}

void FMatchDebugOverlay::CloseHelp(AMatchController& Owner) { if (Help) { Toggle(Owner,false); } }
void FMatchDebugOverlay::Remove(AMatchController& Owner)
{
    CloseHelp(Owner);
    if (Performance) { Toggle(Owner,true); }
}
