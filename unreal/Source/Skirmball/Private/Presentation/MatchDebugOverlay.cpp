#include "MatchDebugOverlay.h"
#include "../Network/MatchController.h"
#if !UE_SERVER
#include "MatchFrameHistogram.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SInvalidationPanel.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
class FPerformanceShortcut final : public IInputProcessor
{
public:
    explicit FPerformanceShortcut(AMatchController& InOwner) : Owner(&InOwner) {}
    void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}

    bool HandleKeyDownEvent(FSlateApplication& App, const FKeyEvent& Event) override
    {
        if (Event.GetKey() != EKeys::D) { return false; }
        const auto* Player = Owner.IsValid() ? Owner->GetLocalPlayer() : nullptr;
        const auto* Viewport = Player ? Player->ViewportClient.Get() : nullptr;
        if (!Viewport || App.GetActiveTopLevelRegularWindow() != Viewport->GetWindow()) { return false; }
#if WITH_EDITOR
        if (Owner->GetWorld()->IsPlayInEditor())
        {
            const auto GameWidget = Viewport->GetGameViewportWidget();
            if (!GameWidget || (!GameWidget->HasKeyboardFocus() && !GameWidget->HasFocusedDescendants())) { return false; }
        }
#endif
        if (!Event.IsRepeat())
        {
            bReserved = Event.IsControlDown();
            if (bReserved) { Owner->TogglePerformance(); }
        }
        return bReserved;
    }

    bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        if (Event.GetKey() != EKeys::D || !bReserved) { return false; }
        bReserved = false;
        return true;
    }

private:
    TWeakObjectPtr<AMatchController> Owner;
    bool bReserved = false;
};
}
#endif

void FMatchDebugOverlay::InitializePerformance(AMatchController& Owner)
{
#if !UE_SERVER
    auto* Player = Owner.GetLocalPlayer();
    if (PerformanceLayer || !Player || !Player->ViewportClient || Player->GetIndexInGameInstance() != 0 ||
        !FSlateApplication::IsInitialized()) { return; }
    PerformanceLayer = SNew(SInvalidationPanel).Visibility(EVisibility::HitTestInvisible)
        [ SAssignNew(Histogram, SMatchFrameHistogram) ];
    Player->ViewportClient->AddViewportWidgetForPlayer(Player, PerformanceLayer.ToSharedRef(), 100);
    Shortcut = MakeShared<FPerformanceShortcut>(Owner);
    FSlateApplication::Get().RegisterInputPreProcessor(Shortcut, 0);
#endif
}

void FMatchDebugOverlay::TogglePerformance()
{
#if !UE_SERVER
    if (!PerformanceLayer) { return; }
    if (PerformanceLayer->GetVisibility().IsVisible())
    {
        PerformanceLayer->SetVisibility(EVisibility::Collapsed);
    }
    else
    {
        Histogram->ResumeSampling();
        PerformanceLayer->SetVisibility(EVisibility::HitTestInvisible);
    }
#endif
}

void FMatchDebugOverlay::ToggleHelp(AMatchController& Owner)
{
#if !UE_SERVER
    auto* Player = Owner.GetLocalPlayer();
    if (!Player || !Player->ViewportClient) { return; }
    if (Help) { CloseHelp(Owner); return; }
    Help = SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(12,45,0,0)).Visibility(EVisibility::HitTestInvisible)
        [ SNew(SBorder).Padding(12).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.02f,.06f,.07f,.97f))
            [ SNew(STextBlock).ColorAndOpacity(FLinearColor::White).Text(FText::FromString(TEXT("COMMANDES\nStick gauche · déplacer et orienter un lancer chargé\n× passe · △ profondeur / défense · □ tir au but / couvert\n○ dash · R3 dégagement · croix directionnelle partenaire\nL2 viser / activer · R2 capacité · L1/R1 équipement\nZQSD / flèches · Maj marche · IJKL ou souris visée\nX passe · T profondeur · F tir/couvert · G dégagement\nEspace dash · C capacité · B/N équipement · Échap préparation"))) ] ];
    Player->ViewportClient->AddViewportWidgetForPlayer(Player, Help.ToSharedRef(), 100);
#endif
}

void FMatchDebugOverlay::CloseHelp(AMatchController& Owner)
{
#if !UE_SERVER
    auto* Player = Owner.GetLocalPlayer();
    if (Help && Player && Player->ViewportClient)
    {
        Player->ViewportClient->RemoveViewportWidgetForPlayer(Player, Help.ToSharedRef());
    }
    Help.Reset();
#endif
}

void FMatchDebugOverlay::Remove(AMatchController& Owner)
{
#if !UE_SERVER
    CloseHelp(Owner);
    if (Shortcut && FSlateApplication::IsInitialized()) { FSlateApplication::Get().UnregisterInputPreProcessor(Shortcut); }
    Shortcut.Reset();
    auto* Player = Owner.GetLocalPlayer();
    if (PerformanceLayer && Player && Player->ViewportClient)
    {
        Player->ViewportClient->RemoveViewportWidgetForPlayer(Player, PerformanceLayer.ToSharedRef());
    }
    PerformanceLayer.Reset();
    Histogram.Reset();
#endif
}
