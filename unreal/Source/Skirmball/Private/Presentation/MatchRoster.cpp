#include "ArenaHud.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "CapacityNames.h"
#include "CapacityIconRegions.h"
#include "RosterPlate.h"
#include "GamepadPrompts.h"
#include "MatchFonts.h"
#include "Misc/CommandLine.h"
#include "../Match/SportCourt.h"
#include "../Match/SportMatch.h"
#include "../Network/RemoteMatchHistory.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#if !UE_SERVER
#include "CommonInputSubsystem.h"
#endif

namespace
{
const FLinearColor Ink(FColor(14, 27, 30)), Panel(FColor(26, 49, 54)), Inset(FColor(16, 34, 39));
const FLinearColor Trim(FColor(61, 87, 90)), ScorePanel(FColor(14, 33, 38)), BarLine(FColor(56, 84, 87));
// Unity's GUIStyle rasterizes the authored ink in linear space before compositing it on the plate.
const FLinearColor Paper(FColor(241, 220, 169)), Muted(FColor(114, 148, 142)), BadgeInk(FColor(1, 4, 5));
const FLinearColor TeamCaption[] = {FLinearColor(FColor(66, 218, 228)), FLinearColor(FColor(255, 92, 75))};
const TCHAR* TeamName(bool Home) { return Home ? TEXT("AQUA") : TEXT("CORAIL"); }
FLinearColor BlendRosterInk(FLinearColor From, FLinearColor To, float Amount)
{
    // The authored GUI palette interpolates sRGB channels before writing the plate to the screen.
    const FColor A = From.ToFColorSRGB(), B = To.ToFColorSRGB();
    const auto Channel = [Amount](uint8 Left, uint8 Right) {
        return static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(float(Left), float(Right), Amount)));
    };
    return FLinearColor(FColor(Channel(A.R,B.R), Channel(A.G,B.G), Channel(A.B,B.B)));
}
FString LockerPrompt(const FMatchFrame& Frame, int Seat, bool Gamepad, bool Sony)
{
    const auto& View = Frame.Gestures[Seat];
    if (View.LockerStation < 0) { return FString::Printf(TEXT("Vestiaire · %d cr."), View.LockerCredits); }
    const uint8 Sold = Seat < Frame.HomeSize ? Frame.SoldHome : Frame.SoldAway;
    if (Sold & (1u << View.LockerStation)) { return TEXT("Vendu"); }
    const auto Item = Skirmball::FLockerRoom::OfferAt(Frame.StockCycle, View.LockerStation);
    for (int Slot = 0; Slot < 3; ++Slot)
    {
        if (((View.Loadout >> (4 * Slot)) & 15) == static_cast<int>(Item)) { return TEXT("Déjà équipé"); }
    }
    const int Price = Skirmball::FLoadout::Price(Item);
    if (View.LockerCredits < Price) { return TEXT("Crédits insuffisants"); }
    const TCHAR* Key = Gamepad ? (Sony ? TEXT("□ ") : TEXT("X ")) : TEXT("F · ");
    return FString::Printf(TEXT("%s%s · %d cr."), Key, Skirmball::CapacityLabels[static_cast<int>(Item)], Price);
}

// Cells occupy disjoint rectangles. Preserve the layer order inside each cell and submit the same
// layer across the row so Canvas can share the plate, icon-sheet and font batches.
template<class... Layers>
void DrawRosterCells(int Count, const Layers&... Paint)
{
#if !UE_BUILD_SHIPPING
    static const bool Separate = FParse::Param(FCommandLine::Get(), TEXT("SkirmballSeparateRosterCells"));
    if (Separate)
    {
        for (int I = 0; I < Count; ++I) { (Paint(I), ...); }
        return;
    }
#endif
    const auto Across = [Count](const auto& Layer) {
        for (int I = 0; I < Count; ++I) { Layer(I); }
    };
    (Across(Paint), ...);
}

struct FWing
{
    TArray<int, TInlineAllocator<4>> Locals, Allies;
};
}

void AArenaHud::DrawRoster(const FMatchView& View, const int (&LocalSlots)[8], const FVector2D (&Positions)[8], FVector2D BallAt)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_DrawRoster);
    const FMatchFrame& Frame = View.From;
    const auto* Fonts = GetGameInstance()->GetSubsystem<UMatchFonts>();
    if (!Fonts) { return; }
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    const float Scale = FMath::Clamp(FMath::Min(W / 1250.f, H / 660.f), .48f, 1.7f);
    const float Top = H * .85f, Mid = W * .5f, PanelTop = Top + 4 * Scale;
    const float Height = H - Top - 8 * Scale, CenterWidth = 172 * Scale;
    DrawRect(Ink, 0, Top, W, H - Top);
    DrawRect(BarLine, 0, Top, W, 2 * Scale);
    Skirmball::DrawRosterPlate(*Canvas, Mid - CenterWidth * .5f, PanelTop, CenterWidth, Height, 8 * Scale, ScorePanel);
    Skirmball::DrawRosterPlate(*Canvas, Mid - CenterWidth * .5f, PanelTop, CenterWidth, Height, 8 * Scale, BarLine, Scale);
    const float HalfWidth = CenterWidth * .5f;
    for (int Team = 0; Team < 2; ++Team)
    {
        const bool Home = Team == 0;
        const float X = Mid + (Home ? -HalfWidth : 0.f);
        Fonts->Draw(*Canvas, TeamName(Home), {X + (Home ? 4 : 33) * Scale, PanelTop + 2 * Scale},
                    {HalfWidth - 36 * Scale, 24 * Scale}, EMatchFace::Condensed, 15 * Scale,
                    TeamCaption[Team], EMatchTextAlign::Centre);
        Fonts->Draw(*Canvas, FString::FromInt(Home ? Frame.Home : Frame.Away),
                    {Home ? X + HalfWidth - 32 * Scale : X + 3 * Scale, PanelTop}, {29 * Scale, 27 * Scale},
                    EMatchFace::Display, 23 * Scale, Paper, EMatchTextAlign::Centre);
    }
    const FString Clock = Frame.bPractice ? TEXT("ENTRAÎNEMENT") : Frame.bGoldenGoal ? TEXT("BUT EN OR")
        : FString::Printf(TEXT("%d:%02d"), Frame.SecondsLeft / 60, Frame.SecondsLeft % 60);
    Fonts->Draw(*Canvas, Clock, {Mid - HalfWidth, PanelTop + 24 * Scale}, {CenterWidth, 19 * Scale},
                EMatchFace::Condensed, 14 * Scale, FLinearColor::White, EMatchTextAlign::Centre);
    const float MapH = FMath::Clamp(Height - 48 * Scale, 12 * Scale, 69 * Scale);
    const float MapW = Minimap ? MapH * Minimap->GetSizeX() / Minimap->GetSizeY()
        : MapH * Skirmball::FSportCourt::Width() / Skirmball::FSportCourt::Height();
    const float MapY = PanelTop + Height - MapH - Scale;
    if (Minimap) { DrawTexture(Minimap, Mid - MapW * .5f, MapY, MapW, MapH, 0, 0, 1, 1); }
    const auto Dot = [&](FVector2D At, FLinearColor Color, float Radius, bool Hollow)
    {
        const float X = FMath::Clamp(float(Mid + At.X * MapW / Skirmball::FSportCourt::Width()),
            Mid - MapW * .5f + 3 * Scale, Mid + MapW * .5f - 3 * Scale);
        const float Y = FMath::Clamp(float(MapY + (.5f - At.Y / Skirmball::FSportCourt::Height()) * MapH),
            MapY + 3 * Scale, MapY + MapH - 3 * Scale);
        Radius *= Scale;
        Skirmball::DrawRosterPlate(*Canvas, X - Radius, Y - Radius, 2 * Radius, 2 * Radius, Radius, Color, Hollow ? Scale : 0.f);
    };
    int Teams = 0, LocalCount = 0;
    for (int I = 0; I < Frame.Players.Num(); ++I)
    {
        const bool Home = I < Frame.HomeSize;
        if (LocalSlots[I] >= 0) { Teams |= Home ? 1 : 2; ++LocalCount; }
        if (!Frame.Status[I]) { continue; }
        const bool InLocker = (Frame.Pose[I] & 4) != 0;
        const auto Gate = Skirmball::FSportCourt::Gate(Home ? 4 : 5);
        const FVector2D At = InLocker ? FVector2D(Gate.X, Gate.Y) : Positions[I];
        Dot(At, FChallengerMarkers::SeatColor(LocalSlots[I], Home), LocalSlots[I] >= 0 ? 2.7f : 1.7f, InLocker);
    }
    const bool Carried = View.Ball.State.Carrier >= 0;
    Dot(BallAt, FLinearColor(FColor(247,194,117)), Carried ? 4.5f : 2.5f, Carried);

    FWing Wings[2];
    int LocalIndex = 0;
    for (int Slot = 0; Slot < 4; ++Slot)
    {
        for (int I = 0; I < Frame.Players.Num(); ++I)
        {
            if (LocalSlots[I] != Slot) { continue; }
            const int Wing = Teams == 3 ? int(I >= Frame.HomeSize) : int(LocalIndex >= (LocalCount + 1) / 2);
            Wings[Wing].Locals.Add(I);
            ++LocalIndex;
        }
    }
    bool NextLeft = false;
    for (int I = 0; I < Frame.Players.Num(); ++I)
    {
        const int Team = int(I >= Frame.HomeSize);
        if (LocalSlots[I] >= 0 || !(Teams & (1 << Team))) { continue; }
        const int Wing = Teams == 3 ? Team : int(!(LocalCount > 1 && NextLeft));
        Wings[Wing].Allies.Add(I);
        NextLeft = !NextLeft;
    }
    const float Gap = 4 * Scale, Width = Mid - CenterWidth * .5f - 20 * Scale;
    for (int Side = 0; Side < 2; ++Side)
    {
        const auto& Wing = Wings[Side];
        const float Edge = Mid + (Side ? 1 : -1) * (CenterWidth * .5f + 8 * Scale);
        const int Allies = Wing.Allies.Num();
        const float Row = !Allies ? 0.f : Wing.Locals.IsEmpty() ? FMath::Min(29 * Scale, (Height - Gap * (Allies - 1)) / Allies)
                                                               : FMath::Clamp(Height * .22f, 20 * Scale, 25 * Scale);
        const auto Left = [&](int Count, float Cell) { return Side ? Edge : Edge - Count * (Cell + Gap) + Gap; };
        if (const int Count = Wing.Locals.Num())
        {
            const float Cell = FMath::Min(354 * Scale, (Width - (Count - 1) * Gap) / Count);
            for (int I = 0; I < Count; ++I)
            {
                const int Seat = Wing.Locals[I];
                DrawRosterCard(View, Seat, LocalSlots[Seat], {Left(Count, Cell) + I * (Cell + Gap), PanelTop},
                    {Cell, Height - (Row > 0 ? Row + Gap : 0)}, Scale);
            }
        }
        if (const int Count = Wing.Allies.Num())
        {
            const bool Stacked = Wing.Locals.IsEmpty();
            const float Cell = FMath::Min(248 * Scale, Stacked ? Width : (Width - (Count - 1) * Gap) / Count);
            const float StartY = Stacked ? PanelTop + (Height - (Row + Gap) * Count + Gap) * .5f : PanelTop + Height - Row;
            struct FAllyCell { int Seat; float X, Y; };
            FAllyCell Cells[Skirmball::FSportMatch::MaxPlayers];
            for (int I = 0; I < Count; ++I)
            {
                Cells[I] = {Wing.Allies[I], Stacked ? Left(1, Cell) : Left(Count, Cell) + I * (Cell + Gap),
                            StartY + (Stacked ? I * (Row + Gap) : 0)};
            }
            const auto Plate = [&](int I) {
                Skirmball::DrawRosterPlate(*Canvas, Cells[I].X, Cells[I].Y, Cell, Row, 4 * Scale, Panel);
            };
            const auto Labels = [&](int I) {
                const auto [Seat, X, Y] = Cells[I];
                const bool Home = Seat < Frame.HomeSize;
                const FString Name = FString::Printf(TEXT("%s %d"), Home ? TEXT("Aqua") : TEXT("Corail"), 1 + Seat - (Home ? 0 : Frame.HomeSize));
                Fonts->Draw(*Canvas, Name, {X + 8 * Scale, Y}, {Cell - 79 * Scale, Row - 3 * Scale}, EMatchFace::Body, 13 * Scale, Muted);
                const FString Health = Frame.Status[Seat] ? FString::Printf(TEXT("%u / 150"), Frame.Status[Seat]) : TEXT("KO");
                Fonts->Draw(*Canvas, Health, {X + Cell - 74 * Scale, Y}, {65 * Scale, Row - 3 * Scale},
                            EMatchFace::Condensed, 15 * Scale, Frame.Status[Seat] ? Paper : FChallengerMarkers::TeamColor(false), EMatchTextAlign::Right);
            };
            const auto HealthBar = [&](int I) {
                const auto [Seat, X, Y] = Cells[I];
                Skirmball::DrawRosterPlate(*Canvas, X + 8 * Scale, Y + Row - 4 * Scale, Cell - 16 * Scale, 2 * Scale, Scale, Inset);
                Skirmball::DrawRosterPlate(*Canvas, X + 8 * Scale, Y + Row - 4 * Scale,
                    (Cell - 16 * Scale) * Frame.Status[Seat] / Skirmball::FPersonalCapacity::MaximumHealth, 2 * Scale, Scale,
                    FChallengerMarkers::TeamColor(Seat < Frame.HomeSize));
            };
            DrawRosterCells(Count, Plate, Labels, HealthBar);
        }
    }
}

void AArenaHud::DrawRosterCard(const FMatchView& View, int Seat, int LocalSlot, FVector2D At, FVector2D Size, float Scale)
{
    const auto& Frame = View.From;
    const double Time = GetWorld()->GetRealTimeSeconds();
    const auto* Fonts = GetGameInstance()->GetSubsystem<UMatchFonts>();
    if (!Fonts) { return; }
    const bool Home = Seat < Frame.HomeSize;
    const FLinearColor Accent = FChallengerMarkers::SeatColor(LocalSlot, Home);
    const auto& Gesture = Frame.Gestures[Seat];
    const int Active = Frame.Equipment[Seat], Selected = Gesture.Loadout >> 12;
    auto& Selection = RosterSelections[LocalSlot];
    if (Selection.Seat != Seat || View.Tick < Selection.LastMatchTick) { Selection.SwitchedAt = Time - 1.; }
    else if (Selection.Equipment != Active) { Selection.SwitchedAt = Time; }
    Selection.Seat = Seat;
    Selection.Equipment = Active;
    Selection.LastMatchTick = View.Tick;
    const float Age = float(Time - Selection.SwitchedAt);
    Skirmball::DrawRosterPlate(*Canvas, At.X, At.Y, Size.X, Size.Y, 8 * Scale, Trim);
    Skirmball::DrawRosterPlate(*Canvas, At.X + Scale, At.Y + Scale, Size.X - 2 * Scale, Size.Y - 2 * Scale, 7 * Scale, Panel);
    const float X = At.X + 8 * Scale, Y = At.Y + 2 * Scale, W = Size.X - 16 * Scale;
    Skirmball::DrawRosterPlate(*Canvas, X, Y + Scale, 34 * Scale, 20 * Scale, 4 * Scale, Accent);
    Fonts->Draw(*Canvas, FString::Printf(TEXT("J%d"), LocalSlot + 1), {X + 5 * Scale, Y - Scale}, {30 * Scale, 22 * Scale},
                EMatchFace::Display, 21 * Scale, BadgeInk);
    if (W >= 150 * Scale)
    {
        Fonts->Draw(*Canvas, TeamName(Home), {X + 39 * Scale, Y}, {W - 117 * Scale, 22 * Scale}, EMatchFace::Body, 13 * Scale, Muted);
    }
    const FString Hp = Frame.Status[Seat] ? FString::Printf(TEXT("%u / 150"), Frame.Status[Seat]) : TEXT("KO");
    Fonts->Draw(*Canvas, Hp, {X + W - 82 * Scale, Y - 2 * Scale}, {82 * Scale, 25 * Scale}, EMatchFace::Display, 21 * Scale,
                Frame.Status[Seat] ? Paper : FChallengerMarkers::TeamColor(false), EMatchTextAlign::Right);
    Skirmball::DrawRosterPlate(*Canvas, X, Y + 24 * Scale, W, 5 * Scale, 2 * Scale, Inset);
    Skirmball::DrawRosterPlate(*Canvas, X, Y + 24 * Scale, W * Frame.Status[Seat] / Skirmball::FPersonalCapacity::MaximumHealth,
        5 * Scale, 2 * Scale, Accent);
    if (View.Ball.State.Carrier == Seat && View.Ball.State.Charge)
    {
        Skirmball::DrawRosterPlate(*Canvas, X, Y + 30 * Scale, W * View.ChargePower(), 2 * Scale, Scale,
            FLinearColor(FColor(247,194,117)));
    }
    int Count = 0;
    while (Count < 3 && ((Gesture.Loadout >> (4 * Count)) & 15) < UE_ARRAY_COUNT(Skirmball::CapacityLabels)) { ++Count; }
    if (!Count) { return; }
    bool Gamepad = false, Sony = false;
#if !UE_SERVER
    const auto& Locals = GetGameInstance()->GetLocalPlayers();
    if (Locals.IsValidIndex(LocalSlot))
    {
        auto* Player = Locals[LocalSlot];
        auto* Input = ULocalPlayer::GetSubsystem<UCommonInputSubsystem>(Player);
        Gamepad = Input && Input->GetCurrentInputType() == ECommonInputType::Gamepad;
        Sony = FGamepadPrompts::Family(Player) == ESportGamepadFamily::PlayStation;
    }
#endif
    const float Gap = 4 * Scale, Cell = (Size.X - 10 * Scale - Gap * (Count - 1)) / Count;
    const float Top = At.Y + 34 * Scale, Height = FMath::Max(1.f, float(Size.Y - 38 * Scale));
    const bool InLocker = (Frame.Pose[Seat] & 4) != 0;
    const float CaptionHeight = FMath::Clamp(Height * .28f, 13 * Scale, 19 * Scale);
    const float FontSize = (Cell < 60 * Scale ? 13 : 16) * Scale;
    struct FEquipmentCell { int Item; bool Active; float Left; };
    FEquipmentCell Cells[3];
    for (int Slot = 0; Slot < Count; ++Slot)
    {
        Cells[Slot] = {(Gesture.Loadout >> (4 * Slot)) & 15, Slot == Selected, float(At.X + 5 * Scale + Slot * (Cell + Gap))};
    }
    const auto Plates = [&](int Slot) {
        const auto& Entry = Cells[Slot];
        const float Left = Entry.Left;
        const bool ActiveSlot = Entry.Active;
        const float Flash = ActiveSlot ? 1.f - FMath::SmoothStep(0.f, .43f, Age) : 0.f;
        const float Border = (ActiveSlot ? 1.7f + 1.1f * Flash : 1.f) * Scale;
        const FLinearColor Edge = ActiveSlot ? BlendRosterInk(Accent, FLinearColor::White, .45f * Flash) : Trim;
        const FLinearColor Surface = BlendRosterInk(Inset, Accent, ActiveSlot ? .14f + Flash * .24f : .03f);
        Skirmball::DrawRosterPlate(*Canvas, Left, Top, Cell, Height, 6 * Scale, Edge);
        Skirmball::DrawRosterPlate(*Canvas, Left + Border, Top + Border, Cell - 2 * Border, Height - 2 * Border,
            6 * Scale - Border, Surface);
    };
    const auto Icon = [&](int Slot) {
        const auto [Item, ActiveSlot, Left] = Cells[Slot];
        const float Zoom = ActiveSlot ? 1.03f + .16f * FMath::Sin(UE_PI * FMath::Clamp(Age / .25f, 0.f, 1.f)) : .89f;
        const float Headroom = Height - CaptionHeight - 3 * Scale;
        if (CapacityIcons && Headroom > 0 && Cell > 11 * Scale)
        {
            const FIntRect& Art = Skirmball::CapacityIconRegions[Item];
            const float Fit = FMath::Min((Cell - 11 * Scale) / Art.Width(), Headroom / Art.Height()) * Zoom;
            const float IconW = Art.Width() * Fit, IconH = Art.Height() * Fit;
            const FVector2D Sheet(CapacityIcons->GetSizeX(), CapacityIcons->GetSizeY());
            DrawTexture(CapacityIcons, Left + (Cell - IconW) * .5f, Top + 2 * Scale + (Headroom - IconH) * .5f,
                IconW, IconH, Art.Min.X / Sheet.X, Art.Min.Y / Sheet.Y, Art.Width() / Sheet.X, Art.Height() / Sheet.Y);
        }
    };
    const auto Caption = [&](int Slot) {
        const auto [Item, ActiveSlot, Left] = Cells[Slot];
        if (!InLocker)
        {
            Fonts->Draw(*Canvas, Skirmball::CapacityLabels[Item], {Left + 2 * Scale, Top + Height - CaptionHeight - 2 * Scale},
                        {Cell - 4 * Scale, CaptionHeight}, EMatchFace::Condensed, FontSize,
                        ActiveSlot ? Paper : Muted, EMatchTextAlign::Centre);
        }
    };
    const auto Overlay = [&](int Slot) {
        const auto& Entry = Cells[Slot];
        const float Left = Entry.Left;
        const bool ActiveSlot = Entry.Active;
        if (ActiveSlot && Age >= 0.f && Age < .36f)
        {
            const float Streak = FMath::Min(32 * Scale, Cell * .35f);
            const float Along = FMath::Lerp(5 * Scale, Cell - Streak - 5 * Scale, FMath::SmoothStep(0.f, .36f, Age));
            Skirmball::DrawRosterPlate(*Canvas, Left + Along, Top + Height - 3 * Scale, Streak, 3 * Scale, 1.5f * Scale,
                BlendRosterInk(Accent, FLinearColor::White, .7f));
        }
        if (!ActiveSlot)
        {
            const bool Next = Slot == (Selected + 1) % Count;
            const TCHAR* Hint = Gamepad ? (Sony ? (Next ? TEXT("R1") : TEXT("L1")) : (Next ? TEXT("RB") : TEXT("LB")))
                                        : (Next ? TEXT("N") : TEXT("B"));
            Skirmball::DrawRosterPlate(*Canvas, Left + Cell - 18 * Scale, Top + 2 * Scale, 16 * Scale, 13 * Scale, 3 * Scale, Inset);
            Fonts->Draw(*Canvas, Hint, {Left + Cell - 18 * Scale, Top + 2 * Scale}, {16 * Scale, 13 * Scale},
                        EMatchFace::Condensed, 12 * Scale, Muted, EMatchTextAlign::Centre);
        }
    };
    DrawRosterCells(Count, Plates, Icon, Caption, Overlay);
    if (InLocker)
    {
        const float Left = At.X + 9 * Scale, YPrompt = Top + Height - CaptionHeight - 2 * Scale;
        const float Width = Size.X - 18 * Scale;
        Skirmball::DrawRosterPlate(*Canvas, Left, YPrompt, Width, CaptionHeight, 3 * Scale, Inset);
        Fonts->Draw(*Canvas, LockerPrompt(Frame, Seat, Gamepad, Sony), {Left, YPrompt}, {Width, CaptionHeight},
                    EMatchFace::Condensed, FontSize, Paper, EMatchTextAlign::Centre);
    }
}
