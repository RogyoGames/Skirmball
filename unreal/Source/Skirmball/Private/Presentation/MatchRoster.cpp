#include "ArenaHud.h"

#include "../Match/SportMatch.h"
#include "CapacityNames.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

void AArenaHud::DrawLocalRoster(const Skirmball::FSportMatch &Match, const int (&LocalSlots)[8], const FVector2D (&Positions)[8], float Fraction)
{
    using namespace Skirmball;
    const float ScreenW = Canvas->SizeX, ScreenH = Canvas->SizeY;
    const float Top = ScreenH * .85f;
    const float Ui = FMath::Min(ScreenW / 1100.f, (ScreenH - Top) / 92.f);
    const float MapW = 134.f * Ui, MapH = ScreenH - Top - 14.f * Ui;
    const FVector2D MapAt((ScreenW - MapW) * .5f, Top + 7.f * Ui);
    const FLinearColor Line(FColor(56, 84, 87)), Cream(FColor(245, 230, 191));
    DrawRect(FLinearColor(FColor(14, 27, 30)), 0, Top, ScreenW, ScreenH - Top);
    DrawRect(Line, 0, Top, ScreenW, 2 * Ui);
    if (Minimap)
    {
        DrawTexture(Minimap, MapAt.X, MapAt.Y, MapW, MapH, 0, 0, 1, 1);
    }
    auto Dot = [&](FPoint P, FLinearColor Color, float Size) {
        const float X = MapAt.X + (.5f + P.X / 101.33333f) * MapW;
        const float Y = MapAt.Y + (.5f - P.Y / 83.33333f) * MapH;
        DrawRect(Color, X - Size * .5f, Y - Size * .5f, Size, Size);
    };
    for (int Team = 0; Team < 2; ++Team)
    {
        const float Span = ScreenW * .5f - 80.f * Ui;
        const float X = Team == 0 ? 12.f * Ui : ScreenW * .5f + 80.f * Ui;
        const FLinearColor Color = FChallengerMarkers::TeamColor(Team == 0);
        const auto Score =
            FString::Printf(TEXT("%s   %d"), Team == 0 ? TEXT("AQUA") : TEXT("CORAIL"), Match.Score(Team));
        DrawText(Score, Color, X, Top + 3.f * Ui, GEngine->GetLargeFont(), Ui);
        const int Count = Match.TeamCount(Team);
        const float Column = Span / Count;
        for (int I = 0; I < Count; ++I)
        {
            const int Seat = Match.TeamStart(Team) + I;
            const auto &P = Match.Player(Seat);
            const int Slot = LocalSlots[Seat];
            const float Pos = X + Column * I;
            const auto Label =
                Slot >= 0 ? FString::Printf(TEXT("J%d"), Slot + 1) : FString::Printf(TEXT("J%d · IA"), I + 1);
            DrawRect(FChallengerMarkers::SeatColor(Slot, Team == 0), Pos, Top + 37 * Ui, 5 * Ui, 11 * Ui);
            DrawText(Label, Cream, Pos + 9 * Ui, Top + 32 * Ui, GEngine->GetMediumFont(), Ui);
            FString Status;
            if (P.IsDown())
            {
                Status = TEXT("AMBULANCE");
            }
            else if (P.bInLocker)
            {
                const auto &Room = Match.Room(Team);
                const int Index = Room.Nearest(P.Position);
                if (Index < 0 || Index / 2 != I)
                {
                    Status = FString::Printf(TEXT("VESTIAIRE · %d cr."), P.Kit.Credits());
                }
                else if (Room.SoldMask() & (1u << Index))
                {
                    Status = TEXT("VENDU");
                }
                else
                {
                    const auto Offer = Room.Offer(Index);
                    Status = FString::Printf(TEXT("%s · %d cr."), CapacityLabels[static_cast<int>(Offer)],
                                             FLoadout::Price(Offer));
                }
            }
            else
            {
                Status = CapacityLabels[static_cast<int>(P.Kit.Active())];
            }
            DrawText(Status, Cream, Pos, Top + 51 * Ui, GEngine->GetSmallFont(), Ui);
            for (int Pip = 0; Pip < 6; ++Pip)
            {
                DrawRect(Pip < P.Health ? Color : Line, Pos + 8 * Pip * Ui, Top + 73 * Ui, 6 * Ui, 3 * Ui);
            }
            const auto &Ball = Match.Ball();
            if (Ball.Carrier == Seat && Ball.Charge)
            {
                DrawRect(Line, Pos, Top + 79 * Ui, Column - 8 * Ui, 4 * Ui);
                DrawRect(FLinearColor::Yellow, Pos, Top + 79 * Ui,
                         (Column - 8 * Ui) * FMath::Clamp(Ball.ChargeSeconds / .65f, 0.f, 1.f), 4 * Ui);
            }
            if (!P.bInLocker && !P.IsDown())
            {
                Dot({float(Positions[Seat].X), float(Positions[Seat].Y)}, Color, 4 * Ui);
            }
        }
    }
    Dot(Fraction < 1.f ? Match.SampleLocalBall(Fraction).Position : Match.Ball().Position, FLinearColor::Yellow, 5 * Ui);
}
