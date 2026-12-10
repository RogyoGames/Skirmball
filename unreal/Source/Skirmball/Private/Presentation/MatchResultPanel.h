#pragma once

#if !UE_SERVER
#include "Widgets/SCompoundWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"

class AMatchController;
class SConstraintCanvas;
struct FMatchFrame;

class SMatchResultPanel final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMatchResultPanel) {}
        SLATE_ARGUMENT(AMatchController*, Owner)
        SLATE_ARGUMENT(const FMatchFrame*, Frame)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event) override;
private:
    FReply Replay();
    void Place(float X, float Y, float W, float H, const TSharedRef<SWidget>& Widget);
    void Label(float X, float Y, float W, float H, FString Text, int Face, int Size, FLinearColor Color, bool Center = false);
    void Box(float X, float Y, float W, float H, FLinearColor Color, const FSlateBrush& Shape);
    float CardScale() const;
    TWeakObjectPtr<AMatchController> Owner;
    TSharedPtr<SConstraintCanvas> Canvas;
    TWeakObjectPtr<class UMatchFonts> Fonts;
    FSlateRoundedBoxBrush PanelBrush {FLinearColor(FColor(14,33,38)), 12.f, FLinearColor(FColor(49,77,80)), 1.5f};
    FSlateRoundedBoxBrush GroupBrush {FLinearColor::White, 5.f};
    FSlateRoundedBoxBrush StripeBrush {FLinearColor::White, 1.5f};
    FSlateRoundedBoxBrush SeatBrush {FLinearColor::White, 3.f};
    FButtonStyle ReplayStyle;
};
#endif
