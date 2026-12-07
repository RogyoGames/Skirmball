#include "ArenaGameMode.h"

#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "../Presentation/ArenaHud.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/SpectatorPawn.h"

AArenaGameMode::AArenaGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    PlayerControllerClass = AMatchController::StaticClass();
    GameStateClass = AMatchState::StaticClass();
    HUDClass = AArenaHud::StaticClass();
    DefaultPawnClass = nullptr;
    SpectatorClass = nullptr;
}

void AArenaGameMode::InitGame(const FString& MapName, const FString& Options, FString& Error)
{
    Super::InitGame(MapName, Options, Error);
    Match = Skirmball::FSportMatch(UGameplayStatics::GetIntOption(Options, TEXT("TeamSize"), 2));
    Match.Reinforce(UGameplayStatics::HasOption(Options, TEXT("Reinforced")));
    if (UGameplayStatics::HasOption(Options, TEXT("Pressure"))) { Match.PreparePressure(); }
}

FString AArenaGameMode::InitNewPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& Id,
    const FString& Options, const FString& Portal)
{
    const FString Error = Super::InitNewPlayer(NewPlayer, Id, Options, Portal);
    if (!Error.IsEmpty()) { return Error; }
    const FString Desired = UGameplayStatics::ParseOption(Options, TEXT("SkirmTeam"));
    if (!Desired.IsEmpty() && Desired != TEXT("0") && Desired != TEXT("1")) { return TEXT("Équipe inconnue."); }
    const int Preferred = Desired.IsEmpty() ? -1 : FCString::Atoi(*Desired);
    const int Size = Match.NumPlayers() / 2;
    auto* Controller = CastChecked<AMatchController>(NewPlayer);
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        const int Team = I % 2, Seat = Team * Size + I / 2;
        if ((Preferred == -1 || Preferred == Team) && !Controllers[Seat].IsValid())
        {
            Controllers[Seat] = Controller;
            Controller->AssignSeat(Seat);
            UE_LOG(LogTemp, Display, TEXT("Skirmball assigned seat %d"), Seat);
            return {};
        }
    }
    return TEXT("Il ne reste aucune place dans cette équipe.");
}

bool AArenaGameMode::SelectOfflineTeam(AMatchController& Controller, int Team)
{
    if (GetNetMode() != NM_Standalone || Team < 0 || Team > 1 || Controller.GetSeat() < 0) { return false; }
    const int Size = Match.NumPlayers() / 2;
    const int OldSeat = Controller.GetSeat();
    if (OldSeat / Size == Team) { return true; }
    for (int Seat = Team * Size; Seat < (Team + 1) * Size; ++Seat)
    {
        if (Controllers[Seat].IsValid()) { continue; }
        Controllers[OldSeat].Reset();
        Controllers[Seat] = &Controller;
        Controller.AssignSeat(Seat);
        return true;
    }
    return false;
}

void AArenaGameMode::Logout(AController* Exiting)
{
    for (auto& Controller : Controllers)
    {
        if (Controller.Get() == Exiting) { Controller.Reset(); }
    }
    Super::Logout(Exiting);
}

void AArenaGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Accumulator += DeltaSeconds;
    while (Accumulator + 1.e-9 >= 1.0 / 60.0)
    {
        Accumulator -= 1.0 / 60.0;
        std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers> Commands {};
        uint8 HumanSeats = 0;
        for (int S = 0; S < Match.NumPlayers(); ++S)
        {
            if (auto* C = Controllers[S].Get())
            {
                const auto Input = C->Consume();
                if (auto* State = GetGameState<AMatchState>()) { State->SetReceipt(S, Input.Sequence); }
                HumanSeats |= (1u << S);
                Commands[S] = {{Input.X / 127.f, Input.Y / 127.f}, {Input.AimX / 127.f, Input.AimY / 127.f}, Input.Held, Input.Pressed, Input.Released, Input.Receiver, Input.Focus};
            }
        }
        Match.Step(Commands, HumanSeats);
        if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
    }
}
