#pragma once

#if !UE_SERVER
#include "Widgets/SCompoundWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"

class AArenaGameMode;
class AMatchController;
class SConstraintCanvas;
class SButton;
namespace Skirmball { struct FMatchPreparation; class FLoadout; }

class SMatchPreparationPanel final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMatchPreparationPanel) {}
        SLATE_ARGUMENT(AMatchController*, Owner)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event) override;
    FReply OnKeyUp(const FGeometry&, const FKeyEvent& Event) override;
    FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override;
private:
    using FCaption = TAttribute<FText>;
    using FTest = TAttribute<bool>;
    using FAction = TFunction<void()>;
    void DrawTeam();
    void SetCapacityContent(const TSharedRef<SButton>& Button, TAttribute<int32> Item, FTest Selected, bool InSlot);
    void DrawFleet();
    void DrawAi();
    void Place(float X, float Y, float W, float H, const TSharedRef<SWidget>& Widget);
    void Box(float X, float Y, float W, float H, FLinearColor Color);
    void Label(float X, float Y, float W, float H, FCaption Text, float Size, bool bMuted = false);
    TSharedRef<SButton> Button(float X, float Y, float W, float H, FCaption Text, FAction Action, FTest Selected = false, FTest Enabled = true);
    FSlateFontInfo Font(float Size, int Face) const;
    Skirmball::FMatchPreparation& Draft() const;
    Skirmball::FLoadout& Kit() const;
    void NextLocal();
    TWeakObjectPtr<AMatchController> Owner;
    TWeakObjectPtr<AArenaGameMode> Mode;
    TSharedPtr<SConstraintCanvas> Canvas;
    TWeakObjectPtr<class UMatchFonts> Fonts;
    FButtonStyle Buttons;
    FSliderStyle Sliders;
    bool bFleetModifier = false;
    FSlateRoundedBoxBrush PanelBrush {FLinearColor::White, 12.f};
    FSlateBrush Portraits[7];
    FSlateBrush CapacityBrushes[10];
};
#endif
