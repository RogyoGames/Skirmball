#include "MatchResultPanel.h"
#include "Engine/World.h"
#if !UE_SERVER
#include "ChallengerMarkers.h"
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchFrame.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "MatchFonts.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
const FLinearColor Surface(FColor(27,52,57));
// The reference result skin linearizes the ink, paper and muted glyph colours before compositing.
const FLinearColor Ink(FColor(1,3,4)), Paper(FColor(241,220,169)), Muted(FColor(114,148,142));
}

void SMatchResultPanel::Place(float X, float Y, float W, float H, const TSharedRef<SWidget>& Widget)
{
    Canvas->AddSlot().Anchors(FAnchors(0,0)).Alignment(FVector2D::ZeroVector).Offset(FMargin(X,Y,W,H))[Widget];
}

void SMatchResultPanel::Box(float X, float Y, float W, float H, FLinearColor Color, const FSlateBrush& Shape)
{
    Place(X,Y,W,H,SNew(SBorder).BorderImage(&Shape).BorderBackgroundColor(Color));
}

float SMatchResultPanel::CardScale() const
{
    const FGeometry& Bounds = GetCachedGeometry();
    const auto Size = Bounds.GetLocalSize();
    if (Size.X <= 0.f || Size.Y <= 0.f) { return 1.f; }
    const float PixelScale = Bounds.GetAccumulatedLayoutTransform().GetScale();
    return FMath::Min3(float(Size.X) / 1020.f, float(Size.Y) / 700.f, 1.9f / FMath::Max(PixelScale, .01f));
}

void SMatchResultPanel::Label(float X, float Y, float W, float H, FString Text, int Face, int Size, FLinearColor Color, bool Center)
{
    // The IMGUI label centres the full font line before clipping it to its authored rectangle.
    Place(X,Y,W,H,SNew(SConstraintCanvas).Clipping(EWidgetClipping::ClipToBounds)
        + SConstraintCanvas::Slot().Anchors(FAnchors(0.f,.5f)).Alignment(FVector2D(0.f,.5f)).Offset(FMargin(0)).AutoSize(true)
        [SNew(SBox).WidthOverride(W)
            [SNew(STextBlock).Text(FText::FromString(Text)).Font(Fonts->Font(static_cast<EMatchFace>(Face), Size))
                .Justification(Center ? ETextJustify::Center : ETextJustify::Left).ColorAndOpacity(Color)]]);
}

void SMatchResultPanel::Construct(const FArguments& Args)
{
    Owner = Args._Owner;
    const auto& Frame = *Args._Frame;
    const bool AquaWon = Frame.Home > Frame.Away;
    const float Height = 280 + 32 * Frame.Results.Num();
    Fonts = Owner->GetGameInstance()->GetSubsystem<UMatchFonts>();
    const FSlateRoundedBoxBrush Gold(FLinearColor(FColor(247,194,117)), 5.f);
    const FSlateRoundedBoxBrush Hover(FLinearColor(FColor(247,201,132)), 5.f);
    ReplayStyle.SetNormal(Gold).SetHovered(Hover).SetPressed(Hover)
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    const TSharedRef<SWidget> Card = SNew(SBox).WidthOverride(1020).HeightOverride(700).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox).WidthOverride(910).HeightOverride(Height)
            [SNew(SBorder).BorderImage(&PanelBrush).Padding(0)[SAssignNew(Canvas,SConstraintCanvas)]]];
    const auto ScaledCard = SNew(SScaleBox).Stretch(EStretch::UserSpecified).UserSpecifiedScale(this,&SMatchResultPanel::CardScale)
        .HAlign(HAlign_Center).VAlign(VAlign_Center)[Card];
    ChildSlot[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(FColor(5,13,15,184))).Padding(0)[ScaledCard]];
    Label(32,16,425,52,AquaWon ? TEXT("Victoire d’Aqua") : TEXT("Victoire de Corail"),2,40,FChallengerMarkers::TeamColor(AquaWon));
    const TCHAR* Reason = Frame.bGoldenGoal ? TEXT("But en or") :
        Frame.bWonByGoalLimit ? TEXT("Limite de buts atteinte") : TEXT("Fin du temps réglementaire");
    Label(32,66,340,26,Reason,0,16,Muted);
    for (int Team = 0; Team < 2; ++Team)
    {
        const float X = 575 + Team * 145;
        Label(X,16,132,24,Team == 0 ? TEXT("AQUA") : TEXT("CORAIL"),1,21,FChallengerMarkers::TeamColor(Team == 0),true);
        Label(X,33,132,64,FString::FromInt(Team == 0 ? Frame.Home : Frame.Away),2,52,(Team == 0) == AquaWon ? Paper : Muted,true);
    }
    Label(699,38,30,43,TEXT("–"),1,21,Muted,true);
    const TCHAR* Columns[] = {TEXT("Buts"),TEXT("Passes déc."),TEXT("Arrêts"),TEXT("Récup."),TEXT("KO infligés"),TEXT("KO subis")};
    Label(44,110,216,24,TEXT("Challenger"),0,16,Muted);
    for (int Col = 0; Col < 6; ++Col) { Label(248+105*Col,110,105,24,Columns[Col],1,21,Muted,true); }
    int Slots[8] {-1,-1,-1,-1,-1,-1,-1,-1};
    for (const ULocalPlayer* Local : Owner->GetGameInstance()->GetLocalPlayers())
    {
        const auto* Controller = Cast<AMatchController>(Local->PlayerController);
        if (Controller && Controller->GetSeat() >= 0 && Controller->GetSeat() < 8) { Slots[Controller->GetSeat()] = Local->GetIndexInGameInstance(); }
    }
    float Y = 140;
    for (int Team = 0; Team < 2; ++Team)
    {
        const int Start = Team == 0 ? 0 : Frame.HomeSize;
        const int End = Team == 0 ? FMath::Min<int>(Frame.HomeSize, Frame.Results.Num()) : Frame.Results.Num();
        const float GroupHeight = (End - Start) * 32;
        Box(32,Y,846,GroupHeight,Surface,GroupBrush);
        Box(33,Y+5,3,GroupHeight-10,FChallengerMarkers::TeamColor(Team == 0),StripeBrush);
        for (int Seat = Start; Seat < End; ++Seat)
        {
            const auto& Row = Frame.Results[Seat];
            Label(46,Y,119,32,FString::Printf(TEXT("%s %d"), Team == 0 ? TEXT("Aqua") : TEXT("Corail"), Seat - Start + 1),0,16,Paper);
            if (Slots[Seat] >= 0)
            {
                Box(160,Y+5,44,22,FChallengerMarkers::SeatColor(Slots[Seat], Team == 0),SeatBrush);
                Label(160,Y+5,44,22,FString::Printf(TEXT("J%d"), Slots[Seat] + 1),1,21,Ink,true);
            }
            const uint32 Values[] = {Row.Goals, Row.Assists, Row.Saves, Row.Steals, Row.OpponentsKnockedOut, Row.TimesKnockedOut};
            for (int Col = 0; Col < 6; ++Col) { Label(248+105*Col,Y,105,32,FString::FromInt(Values[Col]),1,21,Values[Col] ? Paper : Muted,true); }
            Y += 32;
        }
        Y += 10;
    }
    Label(32,Height-64,410,44,TEXT("Entrée  /  A · ×"),0,16,Muted);
    Place(692,Height-64,186,44,SNew(SButton).ButtonStyle(&ReplayStyle).HAlign(HAlign_Center).VAlign(VAlign_Center)
        .OnClicked(this,&SMatchResultPanel::Replay)
        [SNew(STextBlock).Text(FText::FromString(TEXT("Rejouer"))).Font(Fonts->Font(EMatchFace::Condensed, 18.f)).ColorAndOpacity(Ink)]);
}

FReply SMatchResultPanel::Replay()
{
    if (!Owner.IsValid()) { return FReply::Handled(); }
    if (auto* Mode = Owner->GetWorld()->GetAuthGameMode<AArenaGameMode>()) { Mode->ReturnToPreparation(); }
    else { UGameplayStatics::OpenLevel(Owner.Get(), FName(*UGameplayStatics::GetCurrentLevelName(Owner.Get()))); }
    return FReply::Handled();
}

FReply SMatchResultPanel::OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Enter || Event.GetKey() == EKeys::Gamepad_FaceButton_Bottom)
    {
        return Event.IsRepeat() ? FReply::Handled() : Replay();
    }
    return FReply::Unhandled();
}
#endif
