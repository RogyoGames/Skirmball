#include "MatchDebugOverlay.h"
#include "../Network/MatchController.h"
#if !UE_SERVER
#include "MatchFrameHistogram.h"
#include "Misc/CommandLine.h"
#include "CouchLabPanel.h"
#include "../Match/ArenaGameMode.h"
#include "Engine/World.h"
#include "ArenaHud.h"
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
class FMatchShortcuts final : public IInputProcessor
{
public:
    explicit FMatchShortcuts(AMatchController& InOwner) : Owner(&InOwner) {}
    void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}

    bool HandleKeyDownEvent(FSlateApplication& App, const FKeyEvent& Event) override
    {
        const auto Key = Event.GetKey();
        const bool Cycle = Key == EKeys::Tab || Key == EKeys::Gamepad_Special_Left;
        if (!Cycle && Key != EKeys::D && Key != EKeys::M && Key != EKeys::C) { return false; }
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
        if (Event.IsRepeat()) { return Reserved.Contains(Key); }
        Reserved.Remove(Key);
        if (Cycle)
        {
            if (!Owner->CycleCouchDriver()) { return false; }
            Reserved.Add(Key);
            return true;
        }
        if (!Event.IsControlDown()) { return false; }
        if (Key == EKeys::C) { if (!Owner->ToggleCouchLab()) { return false; } }
        else if (Key == EKeys::D) { Owner->TogglePerformance(); }
        else if (auto* Hud = AArenaHud::SharedViewport(*Owner.Get())) { Hud->ToggleSound(); }
        Reserved.Add(Key);
        return true;
    }

    bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        return Reserved.Remove(Event.GetKey()) != 0;
    }

private:
    TWeakObjectPtr<AMatchController> Owner;
    TSet<FKey> Reserved;
};
}
#endif

void FMatchDebugOverlay::InitializePerformance(AMatchController& Owner)
{
#if !UE_SERVER
    auto* Player = Owner.GetLocalPlayer();
    if (PerformanceLayer || !Player || !Player->ViewportClient || Player->GetIndexInGameInstance() != 0 ||
        !FSlateApplication::IsInitialized()) { return; }
    EVisibility Visibility = EVisibility::HitTestInvisible;
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballHidePerformance"))) { Visibility = EVisibility::Collapsed; }
#endif
    PerformanceLayer = SNew(SInvalidationPanel).Visibility(Visibility)
        [ SAssignNew(Histogram, SMatchFrameHistogram) ];
    Histogram->SetSampling(Visibility.IsVisible());
    Player->ViewportClient->AddViewportWidgetForPlayer(Player, PerformanceLayer.ToSharedRef(), 100);
    Shortcut = MakeShared<FMatchShortcuts>(Owner);
    FSlateApplication::Get().RegisterInputPreProcessor(Shortcut, 0);
#endif
}

#if !UE_SERVER && !UE_BUILD_SHIPPING
float FMatchDebugOverlay::VisiblePerformancePeakMs() const
{
    return Histogram && PerformanceLayer && PerformanceLayer->GetVisibility().IsVisible() ? Histogram->VisiblePeakMs() : -1.f;
}
#endif

void FMatchDebugOverlay::TogglePerformance()
{
#if !UE_SERVER
    if (!PerformanceLayer) { return; }
    if (PerformanceLayer->GetVisibility().IsVisible())
    {
        Histogram->SetSampling(false);
        PerformanceLayer->SetVisibility(EVisibility::Collapsed);
    }
    else
    {
        Histogram->SetSampling(true);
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

bool FMatchDebugOverlay::ToggleCouchLab(AMatchController& Owner)
{
#if !UE_SERVER
    if (CouchLayer) { CloseCouchLab(Owner); return true; }
    auto* Player = Owner.GetLocalPlayer();
    const auto* Mode = Owner.GetWorld()->GetAuthGameMode<AArenaGameMode>();
    if (!Mode || Owner.GetNetMode() != NM_Standalone || !Player || !Player->ViewportClient ||
        Mode->LocalPhase() == ELocalMatchPhase::Finished || Mode->LocalPhase() == ELocalMatchPhase::Preparation) { return false; }
    CouchPanel = SNew(SCouchLabPanel).Owner(&Owner);
    CouchLayer = SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible).HAlign(HAlign_Right).VAlign(VAlign_Top)
        .Padding(FMargin(0,14,16,0))[CouchPanel.ToSharedRef()];
    Player->ViewportClient->AddViewportWidgetForPlayer(Player, CouchLayer.ToSharedRef(), 32);
    FInputModeGameAndUI Input;
    Input.SetHideCursorDuringCapture(false);
    Owner.SetInputMode(Input);
    Owner.bShowMouseCursor = true;
    return true;
#else
    return false;
#endif
}

void FMatchDebugOverlay::CloseCouchLab(AMatchController& Owner)
{
#if !UE_SERVER
    if (!CouchLayer) { return; }
    auto* Player = Owner.GetLocalPlayer();
    if (Player && Player->ViewportClient)
    {
        Player->ViewportClient->RemoveViewportWidgetForPlayer(Player, CouchLayer.ToSharedRef());
        const auto* Mode = Owner.GetWorld()->GetAuthGameMode<AArenaGameMode>();
        if (Mode && Mode->LocalPhase() == ELocalMatchPhase::Playing)
        {
            Owner.SetInputMode(FInputModeGameOnly());
            Owner.bShowMouseCursor = false;
        }
    }
    CouchLayer.Reset();
    CouchPanel.Reset();
    PreviousCouchButtons = CapturedCouchButtons = 0;
#endif
}

bool FMatchDebugOverlay::CycleCouchDriver(AMatchController& Owner)
{
#if !UE_SERVER
    if (CouchLayer)
    {
        if (auto* Mode = Owner.GetWorld()->GetAuthGameMode<AArenaGameMode>()) { Mode->CycleCouchDriver(); return true; }
    }
#endif
    return false;
}

bool FMatchDebugOverlay::BlocksCouchPointer()
{
#if !UE_SERVER
    if (CouchPanel && FSlateApplication::IsInitialized())
    {
        const auto& Buttons = FSlateApplication::Get().GetPressedMouseButtons();
        const uint8 Down = uint8(Buttons.Contains(EKeys::LeftMouseButton)) | (uint8(Buttons.Contains(EKeys::RightMouseButton)) << 1);
        const bool Over = CouchPanel->IsHovered();
        CapturedCouchButtons &= Down;
        if (Over) { CapturedCouchButtons |= Down & ~PreviousCouchButtons; }
        PreviousCouchButtons = Down;
        return Over || CapturedCouchButtons != 0;
    }
#endif
    return false;
}

void FMatchDebugOverlay::Remove(AMatchController& Owner)
{
#if !UE_SERVER
    CloseHelp(Owner);
    CloseCouchLab(Owner);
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
