#include "ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Misc/CommandLine.h"
#if !UE_SERVER
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#endif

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
#endif
}

int AArenaGameMode::LocalCount() const
{
    return Setup.PlayableLocals(GetGameInstance()->GetNumLocalPlayers());
}

void AArenaGameMode::AssignLocalSeats()
{
    for (auto& Controller : Controllers) { Controller.Reset(); }
    int Local = 0;
    for (const ULocalPlayer* Player : GetGameInstance()->GetLocalPlayers())
    {
        if (auto* Controller = Cast<AMatchController>(Player->PlayerController))
        {
            const int Seat = !bExhibition && Local < LocalCount() ? Setup.LocalSeat(Local) : INDEX_NONE;
            Controller->AssignSeat(Seat);
            Controller->ClearRoundInput();
            if (Seat != INDEX_NONE) { Controllers[Seat] = Controller; }
        }
        ++Local;
    }
}

void AArenaGameMode::RefreshLocalDevices()
{
#if !UE_SERVER
    TArray<FPlatformUserId> Users;
    IPlatformInputDeviceMapper::Get().GetAllActiveUsers(Users);
    auto* Game = GetGameInstance();
    const int Before = Game->GetNumLocalPlayers();
    for (const FPlatformUserId User : Users)
    {
        if (Game->GetNumLocalPlayers() >= 4) { break; }
        if (!User.IsValid() || Game->FindLocalPlayerFromPlatformUserId(User)) { continue; }
        FString Error;
        Game->CreateLocalPlayer(User, Error, true);
    }
    if (Before != Game->GetNumLocalPlayers()) { AssignLocalSeats(); }
#endif
}

void AArenaGameMode::ResetLocalRound()
{
    Match = Skirmball::FSportMatch(Setup.TeamSize);
    Match.ApplyPreparation(Setup);
    Accumulator = 0;
    bExhibition = false;
    SelectedLocal = 0;
    AssignLocalSeats();
    if (auto* Primary = Cast<AMatchController>(GetWorld()->GetFirstPlayerController())) { Primary->CloseHelp(); }
    if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
    UE_LOG(LogTemp, Display, TEXT("Skirmball preparation size=%d tick=%u home=%d away=%d"),
        Setup.TeamSize, Match.Tick(), Match.Score(0), Match.Score(1));
}

void AArenaGameMode::ChooseFormat(int Size)
{
    if (Phase != ELocalMatchPhase::Preparation || (Size != 2 && Size != 4) || Setup.TeamSize == Size) { return; }
    Setup.TeamSize = Size;
    ResetLocalRound();
}

void AArenaGameMode::SwapLocalTeams()
{
    if (Phase != ELocalMatchPhase::Preparation) { return; }
    Setup.bTogether = !Setup.bTogether;
    SelectedLocal = 0;
    AssignLocalSeats();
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
    AssignLocalSeats();
    Accumulator = 0;
    Phase = ELocalMatchPhase::Playing;
    if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
    UE_LOG(LogTemp, Display, TEXT("Skirmball local kickoff size=%d watch=%d tick=%u kit=%d credits=%d fleet=%d ai=%d%d%d"),
        Setup.TeamSize, bWatch, Match.Tick(), int(Match.Player(0).Kit.Active()), Match.Player(0).Kit.Credits(),
        int(Setup.Fleet.Mode()), int(Setup.Levels[0]), int(Setup.Levels[1]), int(Setup.Levels[2]));
}

void AArenaGameMode::ToggleLocalPause()
{
    if (GetNetMode() != NM_Standalone) { return; }
    if (Phase == ELocalMatchPhase::Finished) { ReturnToPreparation(); return; }
    if (Phase == ELocalMatchPhase::Playing || Phase == ELocalMatchPhase::Paused)
    {
        Phase = Phase == ELocalMatchPhase::Playing ? ELocalMatchPhase::Paused : ELocalMatchPhase::Playing;
        Accumulator = 0;
        for (auto& Controller : Controllers) { if (Controller.IsValid()) { Controller->ClearRoundInput(); } }
    }
}
