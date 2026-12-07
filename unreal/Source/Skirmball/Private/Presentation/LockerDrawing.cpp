#include "LockerDrawing.h"
#include "ChallengerDrawing.h"
#include "MatchCamera.h"
#include "../Match/LockerRoom.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "GameFramework/HUD.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "UObject/GCObject.h"

void FLockerDrawing::Load()
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    for (int Size : {2, 4})
    {
        for (int Team = 0; Team < 2; ++Team)
        {
            Rooms.Add(FImageUtils::ImportFileAsTexture2D(Root / FString::Printf(TEXT("Locker%d%d.png"), Size, Team)));
        }
    }
    Terminal = FImageUtils::ImportFileAsTexture2D(Root / TEXT("Console.png"));
}

void FLockerDrawing::Collect(FReferenceCollector &Collector)
{
    Collector.AddReferencedObjects(Rooms);
    Collector.AddReferencedObject(Terminal);
}

void FLockerDrawing::Draw(AHUD &Hud, const FMatchCamera &Camera, const FMatchFrame &Frame,
                          const TArray<TObjectPtr<UTexture2D>> &Players) const
{
    static const TCHAR *Names[] = {TEXT("Fusil"), TEXT("Grenade"),  TEXT("Tourelle"),   TEXT("Pistolet"),
                                   TEXT("Drone"), TEXT("Bouclier"), TEXT("Réflecteur"), TEXT("Soin"),
                                   TEXT("Boost"), TEXT("Sniper")};
    for (int Team = 0; Team < 2; ++Team)
    {
        if (!Camera.Occupied[Team])
        {
            continue;
        }
        const int Size = Team == 0 ? Frame.HomeSize : Frame.Players.Num() - Frame.HomeSize;
        const int Base = Team == 0 ? 0 : Frame.HomeSize;
        const Skirmball::FLockerRoom Layout(Size);
        const auto &Rect = Camera.Locker[Team];
        const FVector2D Area = Rect.GetSize(), Center = Rect.GetCenter();
        const double Scale = FMath::Min(Area.X / (Layout.Width() + 2.), Area.Y / (Layout.Height() + 2.));
        const double Width = (Layout.Width() + 1.08) * Scale, Height = (Layout.Height() + 1.08) * Scale;
        const FVector2D Corner = Center - FVector2D(Width, Height) * .5;
        auto Project = [&](float X, float Y) { return Center + FVector2D(X, -Y) * Scale; };
        const int Plate = (Size > 2 ? 2 : 0) + Team;
        Hud.DrawRect(FLinearColor(.025f, .033f, .04f, .94f), Rect.Min.X, Rect.Min.Y, Area.X, Area.Y);
        if (Rooms.IsValidIndex(Plate) && Rooms[Plate])
        {
            Hud.DrawTexture(Rooms[Plate], Corner.X, Corner.Y, Width, Height, 0, 0, 1, 1);
        }
        for (int I = 0; I < Size * 2; ++I)
        {
            const auto Place = Layout.Station(I);
            const auto P = Project(Place.X, Place.Y);
            const int Offer = (Frame.Tick / 1800 * 2 + I + 2) % 10;
            const bool Sold = ((Team == 0 ? Frame.SoldHome : Frame.SoldAway) & (1u << I)) != 0;
            if (Terminal)
            {
                Hud.DrawTexture(Terminal, P.X - Scale * 1.2, P.Y - Scale * 1.2, Scale * 2.4, Scale * 2.4, 0, 0, 1, 1);
            }
            const FString Label =
                Sold ? TEXT("Vendu") : FString::Printf(TEXT("J%d · %s"), Base + I / 2 + 1, Names[Offer]);
            Hud.DrawText(Label, FLinearColor::White, P.X - Scale, P.Y + Scale * .85);
        }
        for (int I = Base; I < Base + Size; ++I)
        {
            if (!(Frame.Pose[I] & 4) || !Players.IsValidIndex(I) || !Players[I])
            {
                continue;
            }
            const auto At = Project(Frame.Players[I].X * .01f, Frame.Players[I].Y * .01f);
            const double WidthOnScreen = FChallengerDrawing::Side / FChallengerDrawing::PixelsPerMeter * Scale;
            Hud.DrawTexture(Players[I], At.X - WidthOnScreen * .5, At.Y - WidthOnScreen * .5, WidthOnScreen,
                            WidthOnScreen, 0, 1, 1, -1);
        }
    }
}
