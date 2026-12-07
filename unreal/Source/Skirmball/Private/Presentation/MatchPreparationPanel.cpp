#include "MatchPreparationPanel.h"
#if !UE_SERVER
#include "ArenaHud.h"
#include "GamepadPrompts.h"
#include "Framework/Application/SlateApplication.h"
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
const FLinearColor Ink = FColor(14,33,38);
const FLinearColor Surface = FColor(27,52,57);
const FLinearColor Rail = FColor(49,77,80);
const FLinearColor Paper = FColor(249,239,213);
const FLinearColor Muted = FColor(179,201,197);
const FLinearColor Gold = FColor(247,194,117);
const TCHAR* const Capacities[] = {TEXT("Fusil auto"),TEXT("Impulsion"),TEXT("Tourelle"),TEXT("Pistolet"),TEXT("Compagnon"),
    TEXT("Bouclier"),TEXT("Renvoi"),TEXT("Soin"),TEXT("Booster"),TEXT("Sniper")};
const TCHAR* const Roles[] = {TEXT("Lourd"),TEXT("Rapide"),TEXT("Artillerie"),TEXT("Diffuseur"),TEXT("Onde de choc"),
    TEXT("Barricade"),TEXT("Porteur"),TEXT("Nettoyeur"),TEXT("Ambulance")};
const TCHAR* const Groups[] = {TEXT("Challengers Aqua"), TEXT("Challengers Corail"), TEXT("Robots neutres")};
const TCHAR* const Levels[] = {TEXT("Inactif"),TEXT("Faible"),TEXT("Moyen"),TEXT("Élevé")};
FText Caption(const TCHAR* String) { return FText::FromString(String); }
}

Skirmball::FMatchPreparation& SMatchPreparationPanel::Draft() const { return Mode->Preparation(); }
Skirmball::FLoadout& SMatchPreparationPanel::Kit() const { return Draft().LocalKit(Mode->SelectedLocal); }
void SMatchPreparationPanel::NextLocal() { Mode->SelectedLocal = (Mode->SelectedLocal + 1) % Mode->LocalCount(); }

FSlateFontInfo SMatchPreparationPanel::Font(float Size, int Face) const
{
    return FSlateFontInfo(Fonts[Face], Size * .75f);
}

void SMatchPreparationPanel::Construct(const FArguments& Args)
{
    Owner = Args._Owner;
    Mode = Owner->GetWorld()->GetAuthGameMode<AArenaGameMode>();
    const TCHAR* Faces[] = {TEXT("Barlow-SemiBold.ttf"),TEXT("BarlowCondensed-Bold.ttf"),TEXT("BarlowCondensed-ExtraBoldItalic.ttf")};
    for (int I = 0; I < 3; ++I)
    {
        Fonts[I] = MakeShared<FCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("StadiumMedia/Fonts") / Faces[I],
            EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
    }
    // Barlow does not contain the direction arrows or the controller button outlines.
    FCompositeSubFont& Symbols = Fonts[0]->SubTypefaces.AddDefaulted_GetRef();
    Symbols.Typeface.Fonts.Emplace(NAME_None, FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"),
        EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
    Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x2190, 0x2193));
    Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x25A1, 0x25A1));
    Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x25B3, 0x25B3));
    const FSlateRoundedBoxBrush Shape(FLinearColor::White, 5.f);
    Buttons.SetNormal(Shape).SetHovered(Shape).SetPressed(Shape).SetDisabled(Shape);
    FSlateRoundedBoxBrush Handle(FLinearColor(FColor(125, 132, 131)), 3.f);
    Handle.ImageSize = FVector2D(10,9);
    const FSlateRoundedBoxBrush Track(FLinearColor(FColor(13, 31, 34)), 3.f);
    Sliders.SetNormalBarImage(Track).SetHoveredBarImage(Track).SetNormalThumbImage(Handle).SetHoveredThumbImage(Handle).SetBarThickness(7);
    Buttons.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    const auto* Flat = FCoreStyle::Get().GetBrush("WhiteBrush");
    if (Mode->LocalPhase() != ELocalMatchPhase::Preparation)
    {
        const bool bFinished = Mode->LocalPhase() == ELocalMatchPhase::Finished;
        const FString Title = bFinished ? FString(Mode->WinningTeam()==0 ? TEXT("Aqua") : TEXT("Corail")) + TEXT(" remporte le match") : TEXT("Pause");
        ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SBox).WidthOverride(320).HeightOverride(115)
            [ SNew(SBorder).BorderImage(&PanelBrush).BorderBackgroundColor(Ink).Padding(0)[SAssignNew(Canvas,SConstraintCanvas)] ]
        ];
        Label(18,8,290,35,FText::FromString(Title),24);
        Button(18,58,284,36,Caption(bFinished ? TEXT("Rejouer") : TEXT("Reprendre")),[this] { Mode->ToggleLocalPause(); });
        return;
    }
    ChildSlot
    [
        SNew(SBorder).BorderImage(Flat).BorderBackgroundColor(FLinearColor(FColor(5,15,18,122))).Padding(0)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(1112).HeightOverride(778).Padding(16)
                [
                    SNew(SBorder).BorderImage(&PanelBrush).BorderBackgroundColor(Ink).Padding(0)
                    [ SAssignNew(Canvas, SConstraintCanvas) ]
                ]
            ]
        ]
    ];
    Box(22,21,5,37,Gold);
    Label(40,10,248,56,Caption(TEXT("SKIRMBALL")),40);
    Label(258,22,250,32,Caption(TEXT("Préparation du match")),16);
    Box(22,72,1036,1,Rail);
    DrawTeam();
    DrawFleet();
    DrawAi();
    Box(22,674,1036,1,Rail);
    Label(26,685,560,20,Caption(TEXT("Entrée / Start pour jouer   ·   Échap pour revenir ici")),13,true);
    Label(26,706,540,20,Caption(TEXT("F1 commandes   ·   Ctrl + F performances")),13,true);
    Button(624,689,207,42,Caption(TEXT("Observer les deux IA")),[this] { Mode->StartLocalRound(true); });
    Button(841,689,217,42,Caption(TEXT("Jouer")),[this] { Mode->StartLocalRound(false); },true);
}

void SMatchPreparationPanel::Place(float X,float Y,float W,float H,const TSharedRef<SWidget>& Widget)
{
    Canvas->AddSlot().Anchors(FAnchors(0,0)).Alignment(FVector2D::ZeroVector).Offset(FMargin(X,Y,W,H))[Widget];
}

void SMatchPreparationPanel::Box(float X,float Y,float W,float H,FLinearColor Color)
{
    Place(X,Y,W,H,SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Color).Visibility(EVisibility::HitTestInvisible));
}

void SMatchPreparationPanel::Label(float X,float Y,float W,float H,FCaption Text,float Size,bool bMuted)
{
    Place(X,Y,W,H,SNew(SBox).VAlign(VAlign_Center)[SNew(STextBlock).Text(Text)
        .Font(Font(Size,Size >= 35 ? 2 : Size >= 22 ? 1 : 0)).ColorAndOpacity(bMuted ? Muted : Paper)]);
}

TSharedRef<SWidget> SMatchPreparationPanel::Button(float X,float Y,float W,float H,FCaption Text,FAction Action,FTest Selected,FTest Enabled)
{
    const auto Control = SNew(SButton).ButtonStyle(&Buttons).IsEnabled(Enabled).HAlign(HAlign_Center).VAlign(VAlign_Center)
        .ContentPadding(0).OnClicked_Lambda([Action = MoveTemp(Action)] { Action(); return FReply::Handled(); })
        [ SNew(STextBlock).Text(Text).Font(Font(18,1)).Justification(ETextJustify::Center)
            .ColorAndOpacity_Lambda([Selected,Enabled] { return FSlateColor(Selected.Get() ? Ink : Enabled.Get() ? Paper : Muted); }) ];
    const TWeakPtr<SButton> Weak = Control;
    Control->SetBorderBackgroundColor(TAttribute<FSlateColor>::CreateLambda([Selected,Enabled,Weak]
    {
        const auto Button = Weak.Pin();
        const auto Fill = Selected.Get() ? Gold : Enabled.Get() ? Rail : Surface;
        return FSlateColor(Button && Button->IsHovered() && Enabled.Get() ? FMath::Lerp(Fill, Paper, .16f) : Fill);
    }));
    Place(X,Y,W,H,Control);
    return Control;
}

void SMatchPreparationPanel::DrawTeam()
{
    using namespace Skirmball;
    Label(26,82,200,30,Caption(TEXT("Équipes")),24);
    for (int I = 0; I < 2; ++I)
    {
        const int Size = 2 + I * 2;
        Button(26+116*I,120,110,32,Caption(I ? TEXT("4 contre 4") : TEXT("2 contre 2")),[this,Size] { Mode->ChooseFormat(Size); },
            FTest::CreateLambda([this,Size] { return Draft().TeamSize == Size; }));
    }
    Button(260,120,224,32,FCaption::CreateLambda([this] { return Caption(Draft().bTogether ? TEXT("Manettes ensemble") : TEXT("Manettes alternées")); }),
        [this] { Mode->SwapLocalTeams(); });
    Label(26,172,375,30,Caption(TEXT("Équipement de départ")),24);
    Place(26,215,8,18,SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity_Lambda([this]
    {
        return FSlateColor(FChallengerMarkers::SeatColor(Mode->SelectedLocal,Draft().LocalSeat(Mode->SelectedLocal)<Draft().TeamSize));
    }));
    Label(44,208,292,32,FCaption::CreateLambda([this] { return FText::FromString(FString::Printf(TEXT("J%d  ·  %s  ·  %d crédits"),
        Mode->SelectedLocal+1,Draft().LocalSeat(Mode->SelectedLocal) < Draft().TeamSize ? TEXT("Aqua") : TEXT("Corail"),Kit().Credits())); }),16);
    Button(336,208,148,29,Caption(TEXT("Joueur suivant")),[this] { NextLocal(); },false,FTest::CreateLambda([this] { return Mode->LocalCount()>1; }));
    for (int I = 0; I < 3; ++I)
    {
        const auto SlotButton = Button(26+154*I,250,148,38,FCaption::CreateLambda([this,I] { return I < Kit().Slots() ? Caption(Capacities[int(Kit().Item(I))]) : FText::GetEmpty(); }),
            [this,I] { Kit().Select(I); }, FTest::CreateLambda([this,I] { return Kit().Selection()==I; }),
            FTest::CreateLambda([this,I] { return I < Kit().Slots(); }));
        SlotButton->SetVisibility(TAttribute<EVisibility>::CreateLambda(
            [this,I] { return I < Kit().Slots() ? EVisibility::Visible : EVisibility::Collapsed; }));
    }
    Label(26,296,460,22,Caption(TEXT("Remplacer la capacité sélectionnée")),13,true);
    for (int I = 0; I < 10; ++I)
    {
        const auto Item = static_cast<ECapacity>(I);
        const int Cost = FLoadout::Price(Item);
        Button(26+(I%5)*92,323+(I/5)*50,87,45,FText::FromString(FString::Printf(TEXT("%s\n%d cr."),Capacities[I],Cost)),
            [this,Item] { Kit().ReplaceStarting(Item); }, FTest::CreateLambda([this,Item] { return Kit().Active()==Item; }),
            FTest::CreateLambda([this,Cost] { return Cost <= Kit().Credits() + FLoadout::Price(Kit().Active()); }));
    }
    Button(26,429,219,31,Caption(TEXT("Retirer un emplacement")),[this] { Kit().RemoveStartingSlot(); },false,FTest::CreateLambda([this] { return Kit().Slots()>1; }));
    Button(253,429,231,31,Caption(TEXT("Ajouter un emplacement")),[this] { Kit().AddStartingSlot(); },false,FTest::CreateLambda([this] { return Kit().Slots()<3; }));
    Label(26,484,480,21,FCaption::CreateLambda([this] { return Caption(
        FGamepadPrompts::Family(Owner->GetLocalPlayer()) == ESportGamepadFamily::Xbox
        ? TEXT("Manette  ·  ↑↓ format   ·   ←→ capacité   ·   LB/RB emplacement")
        : TEXT("Manette  ·  ↑↓ format   ·   ←→ capacité   ·   L1/R1 emplacement")); }),13,true);
    Label(26,505,480,21,FCaption::CreateLambda([this] { return Caption(
        FGamepadPrompts::Family(Owner->GetLocalPlayer()) == ESportGamepadFamily::Xbox
        ? TEXT("Y équipes   ·   X joueur   ·   A retirer   ·   RS ajouter")
        : TEXT("△ équipes   ·   □ joueur   ·   × retirer   ·   R3 ajouter")); }),13,true);
}

void SMatchPreparationPanel::DrawFleet()
{
    using namespace Skirmball;
    Box(507,86,1,446,Rail);
    Label(530,82,310,30,Caption(TEXT("Flotte de robots")),24);
    Button(922,86,136,25,Caption(TEXT("Tout à zéro")),[this] { Draft().Fleet.Clear(); });
    const TCHAR* Presets[] = {TEXT("Standard"),TEXT("Renforcée"),TEXT("Sur mesure")};
    for (int I = 0; I < 3; ++I)
    {
        const auto Preset = static_cast<EFleetMode>(I);
        Button(530+I*169,120,I==2 ? 190 : 163,32,Caption(Presets[I]),[this,Preset] { Draft().Fleet.Select(Preset); },
            FTest::CreateLambda([this,Preset] { return Draft().Fleet.Mode()==Preset; }));
    }
    Label(530,159,530,24,FCaption::CreateLambda([this] { return Caption(Draft().Fleet.Mode()==EFleetMode::Custom
        ? TEXT("Effectif visé sur le terrain · renforts par les portes") : TEXT("Arrivées automatiques · modifier une quantité passe en mode Sur mesure")); }),13,true);
    for (int Role = 0; Role < FFleetComposition::RoleCount; ++Role)
    {
        const float Y = Role < 7 ? 185 + 32*Role : 432 + 32*(Role-7);
        Place(530,Y,528,29,SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .ColorAndOpacity_Lambda([this,Role] { return FSlateColor(bFleetModifier && Owner->SelectedFleetRow == Role ? Rail : Surface); }));
        const auto* Hud = AArenaHud::SharedViewport(*Owner.Get());
        FBox2f UV(ForceInit);
        FVector2D IconSize(1,1);
        auto* Texture = Hud ? Hud->FleetArt().Portrait(Role,UV,IconSize) : nullptr;
        if (Texture)
        {
            Portraits[Role].SetResourceObject(Texture);
            Portraits[Role].SetUVRegion(UV);
            IconSize *= 29.f / FMath::Max(IconSize.X,IconSize.Y);
            Place(552.5f-IconSize.X*.5f,Y+(29-IconSize.Y)*.5f,IconSize.X,IconSize.Y,SNew(SImage).Image(&Portraits[Role]));
        }
        Label(578,Y,142,29,Caption(Roles[Role]),16);
        const int Limit = FFleetComposition::Limit(Role);
        Place(719,Y+4,168,21,SNew(SSlider).Style(&Sliders).IsFocusable(false).StepSize(1.f/Limit)
            .Value_Lambda([this,Role,Limit] { return float(Draft().Fleet.Target(Role))/Limit; })
            .OnValueChanged_Lambda([this,Role,Limit](float Value)
            {
                const int Count = FMath::RoundToInt(Value*Limit);
                if (Draft().Fleet.Target(Role) != Count) { Draft().Fleet.Edit(Role,Count); }
            }));
        Button(900,Y+2,43,25,Caption(TEXT("−")),[this,Role] { Draft().Fleet.Edit(Role,Draft().Fleet.Target(Role)-1); },
            false,FTest::CreateLambda([this,Role] { return Draft().Fleet.Target(Role)>0; }));
        Label(956,Y,50,29,FCaption::CreateLambda([this,Role] { return Draft().Fleet.Mode()==EFleetMode::Custom
            ? FText::AsNumber(Draft().Fleet.Target(Role)) : Caption(TEXT("auto")); }),16);
        Button(1007,Y+2,46,25,Caption(TEXT("+")),[this,Role] { Draft().Fleet.Edit(Role,Draft().Fleet.Target(Role)+1); },
            false,FTest::CreateLambda([this,Role,Limit] { return Draft().Fleet.Target(Role)<Limit; }));
    }
    Label(530,410,520,20,Caption(TEXT("Services · maximum simultané, selon les besoins")),13,true);
    Label(530,505,528,21,FCaption::CreateLambda([this] { return Caption(Draft().Fleet.Mode()==EFleetMode::Custom && Draft().Fleet.Target(8)==0
        ? TEXT("Sans ambulance, un K.O. renvoie directement au camp.") : FGamepadPrompts::Family(Owner->GetLocalPlayer()) == ESportGamepadFamily::Xbox
        ? TEXT("Manette · maintenir LT, ↑↓ type, ←→ quantité") : TEXT("Manette · maintenir L2, ↑↓ type, ←→ quantité")); }),13,true);
}

void SMatchPreparationPanel::DrawAi()
{
    using namespace Skirmball;
    Box(22,543,1036,1,Rail);
    Label(26,550,270,31,Caption(TEXT("Niveau de l’IA")),24);
    Label(646,554,410,24,Caption(TEXT("Stick droit · ←→ groupe   ·   ↑↓ niveau")),13,true);
    for (int Group = 0; Group < 3; ++Group)
    {
        const float X = 26+350*Group;
        Box(X,595,6,14,Group < 2 ? FChallengerMarkers::TeamColor(Group==0) : Muted);
        Place(X,655,330,2,SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Gold)
            .Visibility_Lambda([this,Group] { return Group==Owner->SelectedAiGroup && FSlateApplication::Get().IsGamepadAttached() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }));
        Label(X+13,587,290,28,Caption(Groups[Group]),16);
        for (int I = 0; I < 4; ++I)
        {
            const auto Level = static_cast<EAiLevel>(I);
            Button(X+84*I,617,78,33,Caption(Levels[I]),[this,Group,Level] { Owner->SelectedAiGroup=Group; Draft().Levels[Group]=Level; },
                FTest::CreateLambda([this,Group,Level] { return Draft().Levels[Group]==Level; }));
        }
    }
}

FReply SMatchPreparationPanel::OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    using namespace Skirmball;
    if (!Mode.IsValid() || !Owner.IsValid()) { return FReply::Unhandled(); }
    const FKey Key = Event.GetKey();
#if !UE_BUILD_SHIPPING
    static const bool bTracePhysicalPad = FParse::Param(FCommandLine::Get(), TEXT("SkirmballGamepadTrace"));
    if (bTracePhysicalPad && Key.IsGamepadKey() && !Event.IsRepeat())
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball preparation gamepad key=%s user=%d"), *Key.ToString(), Event.GetUserIndex());
    }
#endif
    if (Event.IsRepeat() && (Key == EKeys::Enter || Key == EKeys::Escape || Key.IsGamepadKey())) { return FReply::Handled(); }
    if (!Event.IsRepeat() && (Key == EKeys::F1 || (Event.IsControlDown() && Key == EKeys::F))) { Owner->ToggleDebug(Key == EKeys::F); return FReply::Handled(); }
    if (Key == EKeys::Escape) { Mode->ReturnToPreparation(); return FReply::Handled(); }
    if (Mode->LocalPhase() != ELocalMatchPhase::Preparation)
    {
        if (Key == EKeys::Gamepad_Special_Right || Key == EKeys::Enter) { Mode->ToggleLocalPause(); return FReply::Handled(); }
        return FReply::Unhandled();
    }
    if (Key == EKeys::Gamepad_LeftTrigger) { bFleetModifier = true; }
    else if (Key == EKeys::Enter || Key == EKeys::Gamepad_Special_Right) { Mode->StartLocalRound(false); }
    else if (Key == EKeys::Gamepad_FaceButton_Top) { Mode->SwapLocalTeams(); }
    else if (Key == EKeys::Gamepad_FaceButton_Left) { NextLocal(); }
    else if (Key == EKeys::Gamepad_FaceButton_Bottom) { Kit().RemoveStartingSlot(); }
    else if (Key == EKeys::Gamepad_RightThumbstick) { Kit().AddStartingSlot(); }
    else if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder) { Kit().Cycle(Key==EKeys::Gamepad_RightShoulder ? 1 : -1); }
    else if (Key == EKeys::Gamepad_RightTrigger) { Draft().Fleet.ToggleAutomatic(); }
    else if (Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right) { Owner->SelectedAiGroup = FMath::Clamp(Owner->SelectedAiGroup + (Key==EKeys::Gamepad_RightStick_Right ? 1 : -1),0,2); }
    else if (Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down)
    {
        Draft().Levels[Owner->SelectedAiGroup] = static_cast<EAiLevel>(FMath::Clamp(int(Draft().Levels[Owner->SelectedAiGroup])+(Key==EKeys::Gamepad_RightStick_Up ? 1 : -1),0,3));
    }
    else if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right)
    {
        const int Row = int(Key==EKeys::Gamepad_DPad_Down)-int(Key==EKeys::Gamepad_DPad_Up);
        const int Delta = int(Key==EKeys::Gamepad_DPad_Right)-int(Key==EKeys::Gamepad_DPad_Left);
        if (bFleetModifier || Owner->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > .5f)
        {
            Owner->SelectedFleetRow = (Owner->SelectedFleetRow + Row + FFleetComposition::RoleCount) % FFleetComposition::RoleCount;
            if (Delta) { Draft().Fleet.Edit(Owner->SelectedFleetRow,Draft().Fleet.Target(Owner->SelectedFleetRow)+Delta); }
        }
        else if (Row) { Mode->ChooseFormat(Row < 0 ? 4 : 2); }
        else { Kit().ReplaceStarting(static_cast<ECapacity>((int(Kit().Active()) + Delta + 10) % 10)); }
    }
    else { return FReply::Unhandled(); }
    return FReply::Handled();
}

FReply SMatchPreparationPanel::OnKeyUp(const FGeometry&, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Gamepad_LeftTrigger) { bFleetModifier = false; return FReply::Handled(); }
    return FReply::Unhandled();
}

FReply SMatchPreparationPanel::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    // Keep an unassigned gameplay key from passing through a preparation or pause screen.
    return Event.GetKey().IsGamepadKey() ? FReply::Unhandled() : FReply::Handled();
}
#endif
