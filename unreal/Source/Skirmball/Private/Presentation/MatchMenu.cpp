#include "MatchMenu.h"
#include "../Network/MatchController.h"
#if !UE_SERVER
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/InputSettings.h"
#include "../Network/SportLocalPlayer.h"
#include "../Match/ArenaGameMode.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Images/SImage.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Kismet/GameplayStatics.h"
namespace
{
struct FConfirmArt
{
    explicit FConfirmArt(const TCHAR* Filename)
        : Texture(FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("StadiumMedia") / Filename))
    {
        Brush.SetResourceObject(Texture.Get());
        Brush.ImageSize = FVector2D(28, 28);
        Brush.DrawAs = ESlateBrushDrawType::Image;
    }
    TStrongObjectPtr<UTexture2D> Texture;
    FSlateBrush Brush;
};
}
#endif

TSharedPtr<SWidget> FMatchMenu::Open(AMatchController& Owner)
{
#if !UE_SERVER
    ULocalPlayer* Player = Owner.GetLocalPlayer();
    if (!Player || !Player->ViewportClient || !FSlateApplication::IsInitialized()) { return {}; }
    TSharedPtr<SVerticalBox> Options;
    TSharedPtr<SButton> First;
    TSharedRef<SWidget> Panel = SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SBorder).Padding(20)
            [
                SNew(SBox).WidthOverride(320)
                [
                    SAssignNew(Options, SVerticalBox)
                ]
            ]
        ];

    const int User = FSlateApplication::Get().GetUserIndexForPlatformUser(Player->GetPlatformUserId()).Get(0);
    const auto Sony = MakeShared<FConfirmArt>(TEXT("DualSense-cross.png"));
    const auto Xbox = MakeShared<FConfirmArt>(TEXT("Xbox-a.png"));
    auto Add = [&](const TCHAR* Label, TFunction<void()> Action)
    {
        TSharedPtr<SButton> Button;
        TSharedPtr<SImage> Prompt;
        Options->AddSlot().AutoHeight().Padding(2)
        [
            SAssignNew(Button, SButton)
            .IsFocusable(true)
            .ContentPadding(FMargin(14, 8))
            .OnClicked_Lambda([Action = MoveTemp(Action)]() { Action(); return FReply::Handled(); })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1)
                  [ SNew(STextBlock).Text(FText::FromString(Label)) ]
                + SHorizontalBox::Slot().AutoWidth()
                  [ SAssignNew(Prompt, SImage).DesiredSizeOverride(FVector2D(28,28)) ]
            ]
        ];
        TWeakPtr<SButton> WeakButton = Button;
        TWeakObjectPtr<ULocalPlayer> WeakPlayer(Player);
        Prompt->SetImage(TAttribute<const FSlateBrush*>::CreateLambda([WeakPlayer, Sony, Xbox]()
        {
            auto* Input = WeakPlayer.IsValid() ? UCommonInputSubsystem::Get(WeakPlayer.Get()) : nullptr;
            FString Pad = Input ? Input->GetCurrentGamepadName().ToString() : FString();
            if (WeakPlayer.IsValid() && GEngine)
            {
                if (auto* Devices = GEngine->GetEngineSubsystem<UInputDeviceSubsystem>())
                {
                    const auto Hardware = Devices->GetMostRecentlyUsedHardwareDevice(WeakPlayer->GetPlatformUserId());
                    Pad += Hardware.HardwareDeviceIdentifier.ToString() + Hardware.InputClassName.ToString();
                }
            }
            Pad += ANSI_TO_TCHAR(FPlatformProperties::PlatformName());
            const bool bSony = Pad.Contains(TEXT("Dual")) || Pad.Contains(TEXT("PlayStation")) || Pad.Contains(TEXT("PS5"));
            return bSony ? &Sony->Brush : &Xbox->Brush;
        }));
        Prompt->SetVisibility(TAttribute<EVisibility>::CreateLambda([WeakButton, WeakPlayer, User]()
        {
            auto Target = WeakButton.Pin();
            auto* Input = WeakPlayer.IsValid() ? UCommonInputSubsystem::Get(WeakPlayer.Get()) : nullptr;
            return Target && Target->HasUserFocus(User).IsSet() && Input && Input->GetCurrentInputType() == ECommonInputType::Gamepad
                ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
        }));
        if (!First.IsValid()) { First = Button; }
    };
    TWeakObjectPtr<AMatchController> WeakOwner(&Owner);
    Add(TEXT("Jouer"), [WeakOwner]() { if (WeakOwner.IsValid()) { WeakOwner->ToggleMenu(); } });
    if (Owner.GetNetMode() == NM_Standalone)
    {
        auto ChooseTeam = [WeakOwner](int Team)
        {
            if (auto* Local = WeakOwner.Get())
            {
                auto* Mode = Local->GetWorld()->GetAuthGameMode<AArenaGameMode>();
                auto* Seat = Cast<USportLocalPlayer>(Local->GetLocalPlayer());
                if (Mode && Seat && Mode->SelectOfflineTeam(*Local, Team)) { Seat->PreferredTeam = Team; Local->ToggleMenu(); }
            }
        };
        Add(TEXT("Rejoindre l’équipe turquoise"), [ChooseTeam]() { ChooseTeam(0); });
        Add(TEXT("Rejoindre l’équipe corail"), [ChooseTeam]() { ChooseTeam(1); });
        Add(TEXT("Nouveau match 2 contre 2"), [WeakOwner]()
        {
            if (WeakOwner.IsValid()) { UGameplayStatics::OpenLevel(WeakOwner.Get(), TEXT("/Engine/Maps/Entry"), true, TEXT("TeamSize=2")); }
        });
        Add(TEXT("Nouveau match 4 contre 4"), [WeakOwner]()
        {
            if (WeakOwner.IsValid()) { UGameplayStatics::OpenLevel(WeakOwner.Get(), TEXT("/Engine/Maps/Entry"), true, TEXT("TeamSize=4")); }
        });
    }
    Add(TEXT("Ajouter un joueur local"), [WeakOwner]()
    {
        if (!WeakOwner.IsValid()) { return; }
        auto* Game = WeakOwner->GetGameInstance();
        if (Game && Game->GetNumLocalPlayers() < 4)
        {
            FString Error;
            Game->CreateLocalPlayer(-1, Error, true);
            if (!Error.IsEmpty()) { UE_LOG(LogTemp, Warning, TEXT("Local seat: %s"), *Error); }
        }
    });
    Player->ViewportClient->AddViewportWidgetForPlayer(Player, Panel, 20);
    FSlateApplication::Get().SetUserFocus(User, First, EFocusCause::SetDirectly);
    Owner.bShowMouseCursor = true;
    return Panel;
#else
    return {};
#endif
}

void FMatchMenu::Close(AMatchController& Owner, TSharedPtr<SWidget>& Menu)
{
#if !UE_SERVER
    if (ULocalPlayer* Player = Owner.GetLocalPlayer(); Player && Player->ViewportClient && Menu)
    {
        Player->ViewportClient->RemoveViewportWidgetForPlayer(Player, Menu.ToSharedRef());
        const int User = FSlateApplication::Get().GetUserIndexForPlatformUser(Player->GetPlatformUserId()).Get(0);
        FSlateApplication::Get().SetUserFocusToGameViewport(User);
        Owner.bShowMouseCursor = false;
    }
#endif
    Menu.Reset();
}
