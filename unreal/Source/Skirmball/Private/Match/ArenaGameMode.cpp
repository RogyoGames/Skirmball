#include "ArenaGameMode.h"
#include "Engine/World.h"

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
    int GoalsToWin = Skirmball::FMatchScoreboard::GoalLimit;
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballFinalGoal"))) { GoalsToWin = 1; }
#endif
    Match = Skirmball::FSportMatch(UGameplayStatics::GetIntOption(Options, TEXT("HomeSize"), DefaultSize),
        UGameplayStatics::GetIntOption(Options, TEXT("AwaySize"), DefaultSize), GoalsToWin);
    Rig.BeginRound(Match.NumPlayers());
#if !UE_BUILD_SHIPPING && !UE_SERVER
    bCircleReview = FParse::Param(FCommandLine::Get(),TEXT("SkirmballCircleReview")) && GetNetMode()==NM_Standalone;
    if (bCircleReview || (GetNetMode() == NM_Standalone && GoalLighting.Configure())) { Match.EnableFleet(false); }
    if (GetNetMode() == NM_Standalone)
    {
        RescueReview.Configure();
        GuardReview.Configure();
        PlacementReview.Configure();
        EquipmentReview.Configure();
        OrdnanceSequence.Configure();
    }
#endif
#if UE_SERVER && !UE_BUILD_SHIPPING
    bMeasureTicks = FParse::Param(FCommandLine::Get(),TEXT("SkirmballTickProbe"));
    Rig.SetTimingProbe(GetTimingProbe());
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
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballHealingReview")))
    {
        Setup.Kits[0][0].ReplaceStarting(Skirmball::ECapacity::Heal);
        Match.ApplyDamage(0, 45);
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballLockerReview")))
    {
        Setup.Levels.fill(Skirmball::EAiLevel::Inactive);
        for (int Team = 0; Team < 2; ++Team)
        {
            Setup.Kits[Team][0].RemoveStartingSlot();
            Match.Transport(Match.TeamStart(Team), Match.Room(Team).ToWorld({0, -1}), false);
        }
    }
#endif
    Match.SeedRules(FMath::Rand());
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
        Pose=Body.bHasPosePair && !Body.IsDown() && !Match.IsFinished() ?
            Skirmball::FChallengerPose::Sample(Body.StartPose,Latest,Fraction) : Latest;
        return true;
    }
    const float Alpha=FMath::Clamp(float(Accumulator*60.),0.f,1.f);
    MatchSeconds=(FMath::Max(0.,double(Match.Tick())-1.)+Alpha)/60.;
    if (!Body.bHasPosePair || Body.IsDown() || Match.IsFinished())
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
            Match.StepLocal({}, 0, &Rig);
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
#if UE_SERVER && !UE_BUILD_SHIPPING
        const double InputStart = bMeasureTicks ? FPlatformTime::Seconds() : 0.;
#endif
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
#if UE_SERVER && !UE_BUILD_SHIPPING
        if (bMeasureTicks) { Timing.RecordCommands(FPlatformTime::Seconds() - InputStart); }
#endif
        if (Local) { RouteCouchCommands(Commands); }
#if !UE_BUILD_SHIPPING && !UE_SERVER
        if (bCircleReview)
        {
            Commands = {};
            const float OrbitAngle = Match.ElapsedSeconds() * .8f;
            Commands[0].Move = {FMath::Cos(OrbitAngle), FMath::Sin(OrbitAngle)};
            HumanSeats = 0xff;
        }
        else if (GoalLighting.IsActive())
        {
            GoalLighting.Drive(Match, Commands);
            HumanSeats = 0xff;
        }
        else if (OrdnanceSequence.IsActive())
        {
            Commands = {};
            OrdnanceSequence.Drive(Match);
            HumanSeats = 0xff;
        }
        else if (EquipmentReview.IsActive())
        {
            EquipmentReview.Drive(Match, Setup, Commands);
            HumanSeats = 0xff;
        }
        else if (PlacementReview.IsActive())
        {
            PlacementReview.Drive(Match, Setup, Commands);
            HumanSeats = 0xff;
        }
        else if (GuardReview.IsActive())
        {
            GuardReview.Drive(Match, Commands);
            HumanSeats = 0xff;
        }
        else if (RescueReview.IsActive())
        {
            RescueReview.Drive(Match, Commands);
            HumanSeats = 0xff;
        }
#endif
#if !UE_BUILD_SHIPPING
        static const bool TrackHealing = FParse::Param(FCommandLine::Get(), TEXT("SkirmballHealingReview"));
        const bool WasHealing = TrackHealing && Match.Player(0).Personal.Healing;
#endif
#if !UE_BUILD_SHIPPING
        static const bool OrdnanceReview = FParse::Param(FCommandLine::Get(), TEXT("SkirmballOrdnanceReview"));
        if (OrdnanceReview && (Local ? Match.LocalStepCount() % 360 == 120 : Match.Tick() % 180 == 60) &&
            (Local || HumanSeats == (1u << Match.NumPlayers()) - 1u))
        {
            // The opposition selects the device here. Its throw still travels from its own client.
            static const bool bReviewDeployment = FParse::Param(FCommandLine::Get(), TEXT("SkirmballNetworkDeployment"));
            if (bReviewDeployment && !Local && Match.NumPlayers() == 2)
            {
                const bool bDrone = (Match.Tick() / 180) % 2 != 0;
                Setup.Kits[1][0].ReplaceStarting(bDrone ? Skirmball::ECapacity::Drone : Skirmball::ECapacity::Turret);
                Match.ApplyPreparation(Setup);
                // The three artillery circles land at y=-2. Keep the throw outside their blast radius.
                Match.Transport(1, {-3.f, -8.f}, false);
            }
            for (int Port = 0; Port < 3; ++Port)
            {
                const float X = (Port - 1) * 4.f;
                Match.WarnArtillery({X - 2.f, 4.f}, {X, -2.f}, Port);
            }
            Match.Fire({-4.f, -5.f}, {6.f, 0.f}, 0, .8f, 1, .22f);
            Match.Fire({4.f, -7.f}, {-6.f, 0.f}, 1, .8f, 1, .22f);
            Match.Fire({0.f, 2.f}, {6.f, 0.f}, 0, 1.2f);
            Match.Fire({0.f, 3.f}, {-6.f, 0.f}, 1, 1.2f);
            Match.Fire({0.f, 0.f}, {5.f, 0.f}, -1, 1.2f, 3, .30f);
        }
#endif
#if UE_SERVER && !UE_BUILD_SHIPPING
        const double RulesStart = bMeasureTicks ? FPlatformTime::Seconds() : 0.;
        const double RulesCpu = bMeasureTicks ? FRefereeTiming::ThreadCpuSeconds() : 0.;
#endif
        if (Local) { Match.StepLocal(Commands, HumanSeats, &Rig); }
        else { Match.Step(Commands, HumanSeats, &Rig); }
#if UE_SERVER && !UE_BUILD_SHIPPING
        static const bool bTraceDeployment = FParse::Param(FCommandLine::Get(), TEXT("SkirmballNetworkDeployment"));
        if (bTraceDeployment && Match.NumPlayers() == 2 && (Commands[1].Pressed & Skirmball::Fire))
        {
            const auto& Thrower = Match.Player(1);
            UE_LOG(LogTemp, Display, TEXT("Skirmball referee deployment seat=1 tick=%u kit=%d devices=%d health=%d locker=%d at=%.3f,%.3f"),
                Match.Tick(), int(Thrower.Kit.Active()), Match.NumEmitters(), int(Thrower.Health), int(Thrower.bInLocker),
                Thrower.Position.X, Thrower.Position.Y);
        }
        if (bMeasureTicks)
        {
            Timing.RecordSimulation(FPlatformTime::Seconds() - RulesStart, FRefereeTiming::ThreadCpuSeconds() - RulesCpu);
        }
#endif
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
#if UE_SERVER && !UE_BUILD_SHIPPING
        const double SnapshotStart = bMeasureTicks ? FPlatformTime::Seconds() : 0.;
#endif
        if (auto* State = GetGameState<AMatchState>()) { State->Capture(Match); }
#if UE_SERVER && !UE_BUILD_SHIPPING
        if (bMeasureTicks) { Timing.RecordSnapshot(FPlatformTime::Seconds() - SnapshotStart); }
#endif
        if (Local && Match.IsFinished() && Match.Tick() - Match.FinishTick() >= Skirmball::FMatchScoreboard::CelebrationTicks)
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
