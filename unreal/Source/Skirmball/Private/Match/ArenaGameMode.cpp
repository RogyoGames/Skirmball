#include "ArenaGameMode.h"

#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "../Presentation/ArenaHud.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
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
    const int DefaultSize = UGameplayStatics::GetIntOption(Options, TEXT("TeamSize"), 2);
    Match = Skirmball::FSportMatch(UGameplayStatics::GetIntOption(Options, TEXT("HomeSize"), DefaultSize),
        UGameplayStatics::GetIntOption(Options, TEXT("AwaySize"), DefaultSize));
#if !UE_BUILD_SHIPPING && !UE_SERVER
    bCircleReview = FParse::Param(FCommandLine::Get(),TEXT("SkirmballCircleReview")) && GetNetMode()==NM_Standalone;
    if (bCircleReview) { Match.EnableFleet(false); }
#endif
#if UE_SERVER && !UE_BUILD_SHIPPING
    bMeasureTicks = FParse::Param(FCommandLine::Get(),TEXT("SkirmballTickProbe"));
#endif
    Match.SetEndlessPractice(UGameplayStatics::HasOption(Options, TEXT("EndlessPractice")));
    Setup.TeamSize = DefaultSize == 4 ? 4 : 2;
    if (UGameplayStatics::HasOption(Options, TEXT("Reinforced"))) { Setup.Fleet.Select(Skirmball::EFleetMode::Reinforced); }
    const FString Levels = UGameplayStatics::ParseOption(Options, TEXT("AiLevels"));
    if (!Levels.IsEmpty())
    {
        if (Levels.Len() != 3 || !Levels.IsNumeric()) { Error = TEXT("Invalid AI levels"); return; }
        for (int I = 0; I < 3; ++I)
        {
            if (Levels[I] < '0' || Levels[I] > '3') { Error = TEXT("Invalid AI level"); return; }
            Setup.Levels[I] = static_cast<Skirmball::EAiLevel>(Levels[I] - '0');
        }
    }
    const FString Counts = UGameplayStatics::ParseOption(Options, TEXT("FleetTargets"));
    if (!Counts.IsEmpty())
    {
        TArray<FString> Fields;
        Counts.ParseIntoArray(Fields, TEXT(","), false);
        if (Fields.Num() != Skirmball::FFleetComposition::RoleCount) { Error = TEXT("Invalid fleet"); return; }
        for (int I = 0; I < Fields.Num(); ++I)
        {
            int Count = 0;
            if (!LexTryParseString(Count, *Fields[I]) || Count < 0 || Count > Skirmball::FFleetComposition::Limit(I))
            { Error = TEXT("Invalid fleet quantity"); return; }
            Setup.Fleet.Edit(I, Count);
        }
    }
    Match.ApplyPreparation(Setup);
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
    auto* Controller = CastChecked<AMatchController>(NewPlayer);
    for (int I = 0; I < Skirmball::FSportMatch::MaxPlayers; ++I)
    {
        const int Team = I % 2, Slot = I / 2;
        if (Slot >= Match.TeamCount(Team)) { continue; }
        const int Seat = Match.TeamStart(Team) + Slot;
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

float AArenaGameMode::LocalPresentationFraction() const
{
    return Phase == ELocalMatchPhase::Playing ? FMath::Clamp(float(Accumulator * 120.), 0.f, 1.f) : 1.f;
}

bool AArenaGameMode::SampleLocalChallenger(int Seat, Skirmball::FChallengerPose& Pose, float& MatchSeconds) const
{
    if (Seat<0 || Seat>=Match.NumPlayers()) { return false; }
    const auto& Body=Match.Player(Seat);
    const auto Latest=Skirmball::FChallengerPose::Read(Body);
    if (GetNetMode()==NM_Standalone)
    {
        const float Fraction = LocalPresentationFraction();
        MatchSeconds=FMath::Max(0.f,Match.LocalSeconds()-(1.f-Fraction)*Skirmball::FSportMatch::RuleSeconds);
        Pose=Body.bHasPosePair && !Body.IsDown() && !Body.bInLocker && !Match.IsFinished() ?
            Skirmball::FChallengerPose::Sample(Body.StartPose,Latest,Fraction) : Latest;
        return true;
    }
    const float Alpha=FMath::Clamp(float(Accumulator*60.),0.f,1.f);
    MatchSeconds=(FMath::Max(0.,double(Match.Tick())-1.)+Alpha)/60.;
    if (!Body.bHasPosePair || Body.IsDown() || Body.bInLocker || Match.IsFinished())
    {
        Pose=Latest;
    }
    else
    {
        Pose=Alpha<.5f ? Skirmball::FChallengerPose::Sample(Body.StartPose,Body.HalfPose,Alpha*2.f)
            : Skirmball::FChallengerPose::Sample(Body.HalfPose,Latest,(Alpha-.5f)*2.f);
    }
    return true;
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
#if UE_SERVER && !UE_BUILD_SHIPPING
    const double StartedAt = bMeasureTicks ? FPlatformTime::Seconds() : 0.;
    const uint32 Before = Match.Tick();
#endif
    if (Phase == ELocalMatchPhase::Preparation && GetWorld()->TimeSeconds >= NextDeviceRefresh)
    {
        RefreshLocalDevices();
        NextDeviceRefresh = GetWorld()->TimeSeconds + .5;
    }
    if (Phase == ELocalMatchPhase::Finished)
    {
        Accumulator += DeltaSeconds;
        while (Accumulator >= 1.0 / 120.0)
        {
            Accumulator -= 1.0 / 120.0;
            Match.StepLocal({}, 0);
        }
        if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
        return;
    }
    if (Phase != ELocalMatchPhase::Playing) { return; }
    Accumulator += DeltaSeconds;
    const bool Local = GetNetMode()==NM_Standalone;
    const double StepDuration = Local ? 1.0/120.0 : 1.0/60.0;
    while (Accumulator + 1.e-9 >= StepDuration)
    {
        Accumulator -= StepDuration;
        std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers> Commands {};
        uint8 HumanSeats = 0;
        for (int S = 0; S < Match.NumPlayers(); ++S)
        {
            if (auto* C = Controllers[S].Get())
            {
                const auto Input = C->Consume();
                if (auto* State = GetGameState<AMatchState>()) { State->SetReceipt(S, Input.Sequence); }
                HumanSeats |= (1u << S);
                Commands[S] = {{Input.X / 127.f, Input.Y / 127.f}, {Input.AimX / 127.f, Input.AimY / 127.f}, Input.Held, Input.Pressed, Input.Released, Input.Receiver, Input.Focus, Input.FocusPressed};
            }
        }
#if !UE_BUILD_SHIPPING && !UE_SERVER
        if (bCircleReview)
        {
            Commands = {};
            const float OrbitAngle = Match.ElapsedSeconds() * .8f;
            Commands[0].Move = {FMath::Cos(OrbitAngle), FMath::Sin(OrbitAngle)};
            HumanSeats = 0xff;
        }
#endif
#if !UE_BUILD_SHIPPING
        static const bool TrackHealing = FParse::Param(FCommandLine::Get(), TEXT("SkirmballHealingReview"));
        const bool WasHealing = TrackHealing && Match.Player(0).Personal.Healing;
#endif
        if (Local) { Match.StepLocal(Commands,HumanSeats); }
        else { Match.Step(Commands,HumanSeats); }
#if !UE_BUILD_SHIPPING
        if (TrackHealing && WasHealing != Match.Player(0).Personal.Healing)
        {
            UE_LOG(LogTemp, Display, TEXT("Skirmball capacity change tick=%u active=%d focus_edge=%d health=%d seat=0"),
                Match.Tick(), int(Match.Player(0).Personal.Healing), int(Commands[0].FocusPressed), Match.Player(0).Health);
        }
#endif
        if (GetNetMode() != NM_Standalone)
        {
            for (int Seat=0; Seat<Match.NumPlayers(); ++Seat)
            {
                if (auto* C=Controllers[Seat].Get())
                {
                    C->CaptureCorrection(Match.Tick(),Match.Player(Seat),Match.Ball().Carrier==Seat,Match.IsFinished());
                }
            }
        }
        if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
        if (Local && Match.IsFinished())
        {
            Phase = ELocalMatchPhase::Finished;
            UE_LOG(LogTemp, Display, TEXT("Skirmball local full time score=%d-%d seconds=%.3f"), Match.Score(0), Match.Score(1), Match.ElapsedSeconds());
            break;
        }
    }
#if UE_SERVER && !UE_BUILD_SHIPPING
    if (bMeasureTicks) { Timing.Record(Before, Match.Tick(), StartedAt); }
#endif
}
