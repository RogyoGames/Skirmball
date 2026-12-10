#include "CouchLabPanel.h"

#if !UE_SERVER
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Input/Reply.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
FText Text(const TCHAR* Label) { return FText::FromString(Label); }

TSharedRef<SButton> Action(TAttribute<FText> Caption, TFunction<void()> Press, TAttribute<bool> Enabled = true)
{
    return SNew(SButton).Text(Caption).IsEnabled(Enabled).IsFocusable(false)
        .OnClicked_Lambda([Press = MoveTemp(Press)] { Press(); return FReply::Handled(); });
}

class SCouchDirectionPad : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCouchDirectionPad) {}
        SLATE_ARGUMENT(AArenaGameMode*, Mode)
        SLATE_ARGUMENT(int, Slot)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args) { Mode = Args._Mode; Slot = Args._Slot; }
    virtual FVector2D ComputeDesiredSize(float) const override { return {46, 46}; }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& List, int32 Layer, const FWidgetStyle&, bool) const override
    {
        const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
        FSlateDrawElement::MakeBox(List, Layer, Geometry.ToPaintGeometry(), Brush, ESlateDrawEffect::None, FLinearColor(.025f,.055f,.065f,1));
        if (Mode.IsValid())
        {
            const auto Axis = Mode->CouchDirection(Slot);
            const FVector2D Centre = Geometry.GetLocalSize() * .5;
            const FVector2D Point = Centre + FVector2D(Axis.X, -Axis.Y) * 21.;
            FSlateDrawElement::MakeBox(List, Layer + 1,
                Geometry.ToPaintGeometry(FVector2f(8,8), FSlateLayoutTransform(FVector2f(Point - FVector2D(4,4)))),
                Brush, ESlateDrawEffect::None, FLinearColor(.43f,.78f,.8f,1));
        }
        return Layer + 1;
    }
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Pointer) override
    {
        if (Pointer.GetEffectingButton() != EKeys::LeftMouseButton) { return FReply::Unhandled(); }
        PointAt(Geometry, Pointer);
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Pointer) override
    {
        if (!HasMouseCapture()) { return FReply::Unhandled(); }
        PointAt(Geometry, Pointer);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent& Pointer) override
    {
        return HasMouseCapture() && Pointer.GetEffectingButton() == EKeys::LeftMouseButton
            ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
    }
private:
    void PointAt(const FGeometry& Geometry, const FPointerEvent& Pointer)
    {
        if (!Mode.IsValid()) { return; }
        const FVector2D Offset = (Geometry.AbsoluteToLocal(Pointer.GetScreenSpacePosition()) - Geometry.GetLocalSize() * .5) / 21.;
        const Skirmball::FPoint Axis{float(Offset.X), float(-Offset.Y)};
        Mode->SetCouchDirection(Slot, Axis.LengthSquared() < .035f ? Skirmball::FPoint{} : Axis);
    }
    TWeakObjectPtr<AArenaGameMode> Mode;
    int Slot = 0;
};
}

void SCouchLabPanel::Construct(const FArguments& Args)
{
    const TWeakObjectPtr<AMatchController> Owner = Args._Owner;
    Mode = Owner->GetWorld()->GetAuthGameMode<AArenaGameMode>();
    TSharedPtr<SVerticalBox> Rows;
    ChildSlot
    [
        SNew(SBox).WidthOverride(382)
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.025f,.052f,.06f,.97f)).Padding(10)
            [
                SAssignNew(Rows,SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(2)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(STextBlock).Text(Text(TEXT("DEBUG · CO-OP LAB")))]
                    + SHorizontalBox::Slot().AutoWidth()[Action(Text(TEXT("Fermer")), [Owner] { if (Owner.IsValid()) { Owner->ToggleCouchLab(); } })]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(2)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().Padding(1)[Action(Text(TEXT("+ Joueur")), [this] { Mode->AddCouchSeat(); },
                        TAttribute<bool>::CreateLambda([this] { return Mode->CanAddCouchSeat(); }))]
                    + SHorizontalBox::Slot().AutoWidth().Padding(1)[Action(Text(TEXT("Tout arrêter")), [this] { Mode->StopCouchSeats(); })]
                    + SHorizontalBox::Slot().AutoWidth().Padding(1)[Action(Text(TEXT("Regrouper")), [this] { Mode->GatherCouchSeats(); })]
                ]
            ]
        ]
    ];
    for (int Slot = 0; Slot < 4; ++Slot) { Rows->AddSlot().AutoHeight().Padding(2)[PlayerRow(Slot)]; }
    Rows->AddSlot().AutoHeight().Padding(2)
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().Padding(1)[Action(Text(TEXT("Pilote · Tab / Select")), [this] { Mode->CycleCouchDriver(); })]
        + SHorizontalBox::Slot().AutoWidth().Padding(1)[Action(Text(TEXT("Devant le vestiaire")), [this] { Mode->ApproachLocker(); },
            TAttribute<bool>::CreateLambda([this] { return Mode->CanApproachLocker(); }))]
    ];
    Rows->AddSlot().AutoHeight().Padding(2)[SNew(STextBlock).Text(Text(TEXT("Manette · Start pour rejoindre   /   Glisser le pad pour déplacer"))).AutoWrapText(true)];
}

TSharedRef<SWidget> SCouchLabPanel::PlayerRow(int Slot)
{
    const auto ShowPad = TAttribute<EVisibility>::CreateLambda([this,Slot] {
        return Mode->CouchSlotSimulated(Slot) && Mode->CouchDriver() != Slot ? EVisibility::Visible : EVisibility::Collapsed;
    });
    return SNew(SBox).Visibility_Lambda([this,Slot] {
        return Mode.IsValid() && Mode->GetGameInstance()->GetNumLocalPlayers() > Slot ? EVisibility::Visible : EVisibility::Collapsed;
    })
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [
                Action(TAttribute<FText>::CreateLambda([this,Slot] {
                    const int Seat = Mode->Preparation().LocalSeat(Slot);
                    return FText::FromString(FString::Printf(TEXT("J%d · %s"), Slot + 1, Seat < Mode->Preparation().TeamSize ? TEXT("Aqua") : TEXT("Corail")));
                }), [this,Slot] { Mode->SwitchCouchTeam(Slot); }, TAttribute<bool>::CreateLambda([this,Slot] { return Mode->CanSwitchCouchTeam(Slot); }))
            ]
            + SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([this,Slot] { return FText::FromString(Mode->CouchInputSource(Slot)); })]
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(3)[SNew(SCouchDirectionPad).Mode(Mode.Get()).Slot(Slot).Visibility(ShowPad)]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2)[SNew(SBox).Visibility(ShowPad)[Action(Text(TEXT("Stop")), [this,Slot] { Mode->SetCouchDirection(Slot, {}); })]]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2)
        [
            Action(TAttribute<FText>::CreateLambda([this,Slot] { return Text(Mode->CouchSlotActive(Slot) ? TEXT("Déconnecter") : TEXT("Reconnecter")); }),
                [this,Slot] { Mode->ToggleCouchSeat(Slot); })
        ]
    ];
}
#endif
