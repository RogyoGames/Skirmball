#include "ArenaGameMode.h"
#include "Engine/World.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "../Network/SportLocalPlayer.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Misc/CommandLine.h"

void AArenaGameMode::StartPlay()
{
    if (GetNetMode() == NM_Standalone)
    {
        Phase = ELocalMatchPhase::Preparation;
#if !UE_BUILD_SHIPPING && !UE_SERVER
        if (bCircleReview) { Phase = ELocalMatchPhase::Playing; }
#endif
        if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
    }
    Super::StartPlay();
#if !UE_BUILD_SHIPPING && !UE_SERVER
    if (GetNetMode() == NM_Standalone && FParse::Param(FCommandLine::Get(), TEXT("SkirmballExhibitionReview")))
    {
        StartLocalRound(true);
    }
    else if (GoalLighting.IsActive() || RescueReview.IsActive() || GuardReview.IsActive() ||
             PlacementReview.IsActive() || EquipmentReview.IsActive() || OrdnanceSequence.IsActive())
    {
        StartLocalRound(false);
    }
#endif
}

int AArenaGameMode::LocalCount() const
{
    return Setup.PlayableLocals(GetGameInstance()->GetNumLocalPlayers());
}

void AArenaGameMode::AssignLocalSeats(bool NewRound)
{
    for (auto& Controller : Controllers) { Controller.Reset(); }
    int Local = 0;
    for (const ULocalPlayer* Player : GetGameInstance()->GetLocalPlayers())
    {
        if (auto* Controller = Cast<AMatchController>(Player->PlayerController))
        {
            const auto* Couch = Cast<USportLocalPlayer>(Player);
            const int Seat = !bExhibition && Couch && Couch->bCouchActive && Local < LocalCount() ? Setup.LocalSeat(Local) : INDEX_NONE;
            if (NewRound || Controller->GetSeat() != Seat)
            {
                Controller->AssignSeat(Seat);
                Controller->ClearRoundInput();
            }
            if (Seat != INDEX_NONE) { Controllers[Seat] = Controller; }
        }
        ++Local;
    }
}

void AArenaGameMode::ResetLocalRound()
{
    Match = Skirmball::FSportMatch(Setup.TeamSize);
    Rig.BeginRound(Match.NumPlayers());
    Match.SeedRules(FMath::Rand());
    Match.ApplyPreparation(Setup);
    Accumulator = 0;
    bExhibition = false;
    SelectedLocal = 0;
    SelectedDriver = INDEX_NONE;
    StopCouchSeats();
    bPausedForController = false;
    UGameInstance* Game = GetGameInstance();
    for (int Index = Game->GetNumLocalPlayers() - 1; Index >= 0; --Index)
    {
        auto* Player = Cast<USportLocalPlayer>(Game->GetLocalPlayers()[Index]);
        if (!Player) { continue; }
        if (Index > 0 && (Player->bSimulatedSeat || Player->bPadMissing))
        {
            Game->RemoveLocalPlayer(Player);
            continue;
        }
        if (Player->bPadMissing) { Player->MatchPad = INPUTDEVICEID_NONE; }
        Player->bPadMissing = false;
        Player->bCouchActive = true;
    }
    AssignLocalSeats(true);
    if (auto* Primary = Cast<AMatchController>(GetWorld()->GetFirstPlayerController())) { Primary->CloseHelp(); }
    if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
    UE_LOG(LogTemp, Display, TEXT("Skirmball preparation size=%d tick=%u home=%d away=%d"),
        Setup.TeamSize, Match.Tick(), Match.Score(0), Match.Score(1));
}

void AArenaGameMode::ChooseFormat(int Size)
{
    if (Phase != ELocalMatchPhase::Preparation || (Size != 2 && Size != 4) || Setup.TeamSize == Size) { return; }
    Setup.SetFormat(Size);
    ResetLocalRound();
}

bool AArenaGameMode::CanChangeLocalTeam() const
{
    return Phase == ELocalMatchPhase::Preparation && Setup.CanChangeTeam(SelectedLocal, ActiveLocalMask());
}

void AArenaGameMode::ChangeLocalTeam()
{
    if (Phase == ELocalMatchPhase::Preparation && Setup.ChangeTeam(SelectedLocal, ActiveLocalMask()))
    {
        AssignLocalSeats();
    }
}

void AArenaGameMode::ReturnToPreparation()
{
    if (GetNetMode() != NM_Standalone || Phase == ELocalMatchPhase::Preparation) { return; }
    Phase = ELocalMatchPhase::Preparation;
    ResetLocalRound();
}

void AArenaGameMode::StartLocalRound(bool bWatch)
{
    if (Phase != ELocalMatchPhase::Preparation) { return; }
    Match.ApplyPreparation(Setup);
    bExhibition = bWatch;
    if (bWatch)
    {
        for (ULocalPlayer* Local : GetGameInstance()->GetLocalPlayers())
        {
            if (auto* Player = Cast<USportLocalPlayer>(Local)) { Player->bCouchActive = false; }
        }
    }
    AssignLocalSeats(true);
    Accumulator = 0;
    Phase = ELocalMatchPhase::Playing;
    RefreshControllerPause();
    if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
    UE_LOG(LogTemp, Display, TEXT("Skirmball local kickoff size=%d watch=%d tick=%u kit=%d credits=%d fleet=%d ai=%d%d%d"),
        Setup.TeamSize, bWatch, Match.Tick(), int(Match.Player(0).Kit.Active()), Match.Player(0).Kit.Credits(),
        int(Setup.Fleet.Mode()), int(Setup.Levels[0]), int(Setup.Levels[1]), int(Setup.Levels[2]));
}

void AArenaGameMode::ToggleLocalPause()
{
    if (GetNetMode() != NM_Standalone) { return; }
    if (Phase == ELocalMatchPhase::Finished) { ReturnToPreparation(); return; }
    if (Phase == ELocalMatchPhase::Paused && HasMissingLocalPad()) { return; }
    if (Phase == ELocalMatchPhase::Playing || Phase == ELocalMatchPhase::Paused)
    {
        Phase = Phase == ELocalMatchPhase::Playing ? ELocalMatchPhase::Paused : ELocalMatchPhase::Playing;
        Accumulator = 0;
        for (auto& Controller : Controllers) { if (Controller.IsValid()) { Controller->ClearRoundInput(); } }
    }
}
