#include "SnapshotProbe.h"

#if !UE_BUILD_SHIPPING
#include "MatchState.h"
#if UE_SERVER
#include "../Match/SportMatch.h"
#endif
#include "MatchProtocol.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"

namespace
{
// Local corpus for comparing codecs on the exact bytes produced by a real match.
class FFrameCorpus
{
public:
    void Record(uint32 Tick, FBitWriter& Wire, FBitReader& Header, uint32 Tag)
    {
        if (Tick < 1200 || Filename.IsEmpty() || bDone) { return; }
        if (Tag & 1u) { UE_LOG(LogTemp, Error, TEXT("Frame corpus requires raw referee frames")); bDone = true; return; }
        if (!File)
        {
            File.Reset(IFileManager::Get().CreateFileWriter(*Filename));
            if (!File) { UE_LOG(LogTemp, Error, TEXT("Cannot open referee frame corpus")); bDone = true; return; }
            uint32 Magic = 0x52464b53u, BodyVersion = Skirmball::MatchProtocolVersion;
            *File << Magic << BodyVersion;
        }
        uint32 Bits = Tag >> 1;
        const int64 Bytes = (Bits + 7) / 8;
        if (File->Tell() + 8 + Bytes <= 2 * 1024 * 1024)
        {
            *File << Tick << Bits;
            File->Serialize(Wire.GetData() + Header.GetPosBits() / 8, Bytes);
            ++Count;
            if (Count % 16 == 0) { File->Flush(); }
        }
        if (File->IsError() || Count >= 320 || File->Tell() + 8 + Bytes > 2 * 1024 * 1024)
        {
            const bool Closed = File->Close();
            UE_LOG(LogTemp, Display, TEXT("Skirmball referee corpus frames=%d saved=%d"), Count, Closed);
            File.Reset();
            bDone = true;
        }
    }

    FFrameCorpus() { FParse::Value(FCommandLine::Get(), TEXT("SkirmballWireCorpus="), Filename); }
private:
    FString Filename;
    TUniquePtr<FArchive> File;
    int Count = 0;
    bool bDone = false;
};

class FSnapshotDigest
{
public:
    void Add(uint32 Value)
    {
        Hash ^= Value;
        Hash *= 16777619u;
    }
    void Add(FIntPoint Point)
    {
        Add(Point.X);
        Add(Point.Y);
    }
    void Add(const FChallengerGesture& G)
    {
        Add(G.MoveX); Add(G.MoveY); Add(G.Sight); Add(G.DashAge); Add(G.LastThrow);
        Add(G.LastShot); Add(G.Kind); Add(G.Power); Add(G.Direction); Add(G.Effects);
        Add(G.Shield); Add(G.Reflector); Add(G.Deflection); Add(G.DashHeading); Add(G.Target); Add(G.Receiver); Add(G.Loadout);
        Add(G.LockerCredits); Add(G.LockerStation);
        Add(G.CentreJumpSteps);
        Add(G.AimKind); Add(G.AimPoint);
        Add(G.KnockoutTick); Add(G.HealDose); Add(G.HealMount); Add(G.FieldReserve); Add(G.Boundary);
        if (G.Boundary) { Add(G.RecoilTick); Add(G.TrailEndTick); Add(G.RecoilStart); Add(G.RecoilEnd); Add(G.RecoilContact); }
        if (G.Effects & 64) { Add(G.KnockoutAt); Add(G.KnockoutHeading); }
        if (G.HasBallContact()) { Add(G.Contact); Add(G.ContactYaw); }
    }
    void Add(const FRobotAppearance& R)
    {
        Add(R.Role); Add(R.Pose); Add(R.Direction); Add(R.StartTick); Add(R.ActionTick); Add(R.Id);
        if (R.Role <= 2) { Add(R.Aim); }
        if (R.Role == 0 || R.Role == 5) { Add(R.Travel); }
        if (R.Role == 0) { Add(R.RightTrack); }
        if (R.Role == 2 || R.Role == 3 || R.Role == 5 || R.Role == 7) { Add(R.WeaponPose); }
        if (R.Role == 6) { Add(R.FieldTick); }
        if (R.Role == 8) { Add(R.RescuePhase); Add(R.Passenger); }
        if (R.IsScanning()) { Add(R.ScanStep); Add(R.ScanBearing); Add(R.ScanTarget); }
    }
    void Add(const FShotAppearance& S)
    {
        Add(S.Id); Add(S.Born); Add(S.Team); Add(S.Style); Add(S.Direction); Add(S.Radius); Add(S.Fade);
        if (S.Style == 1) { Add(S.Landing); Add(S.LifeMs); }
    }
    void Add(const FCourtCue& Cue)
    {
        Add(Cue.At); Add(Cue.Kind); Add(Cue.Born); Add(Cue.Radius); Add(Cue.Value);
        if (Cue.Kind == FCourtCue::Wreck) { Add(Cue.WreckId); Add(Cue.Cleaning); }
        if (Cue.HasWreckAnimation()) { Add(Cue.WreckImpact); }
        if (Cue.Kind == FCourtCue::ArtilleryWarning) { Add(Cue.Origin); Add(Cue.DurationMs); }
        if (Cue.Kind == FCourtCue::SurfaceContact) { Add(Cue.SurfaceTeam); }
    }
    void Add(const FEmitterView& E)
    {
        Add(E.At); Add(E.Born); Add(E.Owner); Add(E.Flags); Add(E.Direction); Add(E.Cooldown); Add(E.Flight); Add(E.Settling);
    }
    template<typename T>
    void Add(const TArray<T>& Items)
    {
        Add(Items.Num());
        for (const T& Item : Items) { Add(Item); }
    }
    uint32 Get() const { return Hash; }
private:
    uint32 Hash = 2166136261u;
};
}

void RecordFrameDelivery(const AMatchState& State)
{
    static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("SkirmballDeliveryTrace"));
    if (!Enabled) { return; }
    const auto* Driver = State.GetWorld()->GetNetDriver();
    const UNetConnection* Connection = Driver ? Driver->ServerConnection.Get() : nullptr;
    if (!Connection) { return; }
    UE_LOG(LogTemp, Display, TEXT("Skirmball world delivery tick=%u received=%d missing=%d late=%d recovered=%d duplicate=%d"),
        State.GetFrame().Tick, Connection->InTotalPackets, Connection->InTotalPacketsLost,
        Connection->GetTotalOutOfOrderPacketsLost(), Connection->GetTotalOutOfOrderPacketsRecovered(),
        Connection->GetTotalOutOfOrderPacketsDuplicate());
}

#if UE_SERVER
void RecordAuthorityScanStarts(const Skirmball::FSportMatch& Match)
{
    static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("SkirmballDeliveryTrace"));
    if (!Enabled) { return; }
    for (int I = 0; I < Match.Fleet().Count(); ++I)
    {
        const auto& Unit = Match.Fleet().Unit(I);
        if (Unit.RescueSlot < 0) { continue; }
        const auto& Mission = Match.Fleet().Rescue(Unit.RescueSlot);
        if (Mission.Phase != Skirmball::ERescuePhase::Pickup && Mission.Phase != Skirmball::ERescuePhase::Delivery) { continue; }
        if (Mission.ScanProgress() * Skirmball::FAmbulanceMission::ScanRuleSteps >= 1.5f) { continue; }
        UE_LOG(LogTemp, Display, TEXT("Skirmball authority scan seat=%d knockout=%u phase=%s tick=%u progress=%.8f"),
            int(Unit.Passenger), uint32(uint16(Match.Player(Unit.Passenger).KnockoutTick)),
            Mission.Phase == Skirmball::ERescuePhase::Delivery ? TEXT("delivery") : TEXT("pickup"), Match.Tick(), Mission.ScanProgress());
    }
}

void RecordAuthorityRobotMotion(const FMatchFrame& Frame)
{
    static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("SkirmballAuthorityRobotMotion"));
    if (!Enabled) { return; }
    FString Points;
    Points.Reserve(24 * Frame.Robots.Num());
    for (int32 I = 0; I < Frame.Robots.Num(); ++I)
    {
        const FIntPoint& At = Frame.Robots[I];
        Points.Appendf(TEXT(" %u:%d:%d"), uint32(Frame.RobotViews[I].Id), At.X, At.Y);
    }
    UE_LOG(LogTemp, Display, TEXT("Skirmball authority robots %u%s"), Frame.Tick, *Points);
}

void RecordAuthorityProjectileMotion(const FMatchFrame& Frame)
{
    static const bool bEnabled = FParse::Param(FCommandLine::Get(), TEXT("SkirmballAuthorityProjectileMotion"));
    if (!bEnabled) { return; }
    FString Points;
    Points.Reserve(36 * Frame.Shots.Num());
    for (int32 I = 0; I < Frame.Shots.Num(); ++I)
    {
        const auto& Shot = Frame.ShotViews[I];
        const auto At = Frame.Shots[I];
        Points.Appendf(TEXT(" %u:%d:%d:%u:%d:%u:%u:%u"), Shot.Id, At.X, At.Y, uint32(Shot.Style),
            int(Shot.Team), uint32(Shot.Direction), uint32(Shot.Fade), uint32(Shot.Born));
    }
    UE_LOG(LogTemp, Display, TEXT("Skirmball authority projectiles %u%s"), Frame.Tick, *Points);
}
#endif

void RecordSnapshot(const FMatchFrame& F)
{
    static const bool Enabled = FParse::Param(FCommandLine::Get(),TEXT("SkirmballStateProbe"));
    if (!Enabled || F.Tick%5 != 0) { return; }
    static const bool MeasureWireSize = FParse::Param(FCommandLine::Get(), TEXT("SkirmballWireProbe"));
    if (MeasureWireSize && F.Tick % 15 == 0)
    {
        FBitWriter Writer(16384, true);
        auto Copy = F;
        bool Complete = false;
        Copy.NetSerialize(Writer, nullptr, Complete);
        if (Complete)
        {
            FBitReader Header(Writer.GetData(), Writer.GetNumBits());
            uint32 Tag = 0;
            Header.SerializeIntPacked(Tag);
            static FFrameCorpus Corpus;
            Corpus.Record(F.Tick, Writer, Header, Tag);
            UE_LOG(LogTemp, Display, TEXT("Skirmball frame payload tick=%u bits=%lld robots=%d shots=%d cues=%d statebits=%u compact=%u"),
                F.Tick, Writer.GetNumBits(), F.Robots.Num(), F.Shots.Num(), F.Cues.Num(), Tag >> 1, Tag & 1);
        }
    }
    static const bool InspectPreparation = FParse::Param(FCommandLine::Get(),TEXT("SkirmballPreparationProbe"));
    if (InspectPreparation && F.Players.Num() == 4 && F.Tick >= 180)
    {
        int Heavy = 0;
        for (const auto& Robot : F.RobotViews) { Heavy += Robot.Role == 0; }
        UE_LOG(LogTemp,Display,TEXT("Skirmball prepared frame tick=%u home=%u robots=%d heavy=%d aqua2=%d,%d coral2=%d,%d"),
            F.Tick,F.HomeSize,F.Robots.Num(),Heavy,F.Players[1].X,F.Players[1].Y,F.Players[3].X,F.Players[3].Y);
    }
    static const bool InspectLockers = FParse::Param(FCommandLine::Get(), TEXT("SkirmballLockerReview"));
    if (InspectLockers && F.HomeSize > 0 && F.Pose.IsValidIndex(F.HomeSize))
    {
        for (int Team = 0; Team < 2; ++Team)
        {
            const int Seat = Team == 0 ? 0 : F.HomeSize;
            UE_LOG(LogTemp, Display, TEXT("Skirmball locker tick=%u team=%d inside=%d sold=%d item=%u gate=%d station=%d credits=%u"),
                   F.Tick, Team, (F.Pose[Seat] & 4) != 0, (Team == 0 ? F.SoldHome : F.SoldAway) & 1,
                   F.Equipment[Seat], (F.GateMask >> (4 + Team)) & 1, F.Gestures[Seat].LockerStation, F.Gestures[Seat].LockerCredits);
        }
    }
    static const bool InspectOrdnance = FParse::Param(FCommandLine::Get(), TEXT("SkirmballOrdnanceReview"));
    if (InspectOrdnance)
    {
        int Launches = 0, Landings = 0, GrenadeTeams = 0;
        for (const auto& Cue : F.Cues)
        {
            if (Cue.Kind == FCourtCue::ArtilleryWarning && Cue.Origin != Cue.At && Cue.DurationMs > 0) { Launches |= 1 << Cue.Value; }
            if (Cue.Kind == FCourtCue::ArtilleryLanding) { Landings |= 1 << Cue.Value; }
        }
        for (int I = 0; I < F.ShotViews.Num(); ++I)
        {
            const auto& Shot = F.ShotViews[I];
            if (Shot.Style == 1 && Shot.Team >= 0 && Shot.LifeMs > 0 && Shot.Landing != F.Shots[I]) { GrenadeTeams |= 1 << Shot.Team; }
        }
        UE_LOG(LogTemp, Display, TEXT("Skirmball ordnance tick=%u launch=%d impact=%d grenade=%d"), F.Tick, Launches, Landings, GrenadeTeams);
    }
    FSnapshotDigest Digest;
    Digest.Add(F.Tick); Digest.Add(F.Players); Digest.Add(F.Status); Digest.Add(F.Heading); Digest.Add(F.Pose);
    Digest.Add(F.Velocities); Digest.Add(F.Receipts); Digest.Add(F.Equipment); Digest.Add(F.Gestures);
    Digest.Add(F.LeadingDefender); Digest.Add(F.GoalFinisher); Digest.Add(F.GoalAssistant);
    Digest.Add(F.LastGoal); Digest.Add(F.LastScorer); Digest.Add(F.GoalY); Digest.Add(F.SoldHome); Digest.Add(F.SoldAway); Digest.Add(F.StockCycle); Digest.Add(F.StockChangedTick);
    Digest.Add(F.GateMask); Digest.Add(F.BallHeight); Digest.Add(F.BallFlight); Digest.Add(F.BallLaunchTick); Digest.Add(F.bWaitingForKickoff);
    Digest.Add(F.BallBearing); Digest.Add(F.BallCharge); Digest.Add(F.ChargePower); Digest.Add(F.Robots);
    Digest.Add(F.RobotViews); Digest.Add(F.Shots); Digest.Add(F.ShotViews); Digest.Add(F.BallRotation); Digest.Add(F.Ball); Digest.Add(F.Carrier);
    Digest.Add(F.BallHistory.Num());
    for (const auto& B : F.BallHistory)
    {
        Digest.Add(B.At); Digest.Add(B.Bearing); Digest.Add(B.Rotation); Digest.Add(B.Height);
        Digest.Add(B.Carrier); Digest.Add(B.Flight); Digest.Add(B.Charge); Digest.Add(B.Power); Digest.Add(B.bWaiting);
    }
    Digest.Add(F.BallPhaseSamples.Num());
    for (const auto& Mark : F.BallPhaseSamples)
    {
        const auto& B = Mark.Ball;
        Digest.Add(Mark.Tick); Digest.Add(B.At); Digest.Add(B.Bearing); Digest.Add(B.Rotation); Digest.Add(B.Height);
        Digest.Add(B.Carrier); Digest.Add(B.Flight); Digest.Add(B.Charge); Digest.Add(B.Power); Digest.Add(B.bWaiting);
    }
    Digest.Add(F.Cues); Digest.Add(F.Emitters);
    Digest.Add(F.HomeSize); Digest.Add(F.Home); Digest.Add(F.Away); Digest.Add(F.bFinished);
    for (const auto& Row : F.Results)
    {
        Digest.Add(Row.Goals); Digest.Add(Row.Assists); Digest.Add(Row.Saves);
        Digest.Add(Row.Steals); Digest.Add(Row.OpponentsKnockedOut); Digest.Add(Row.TimesKnockedOut);
    }
    Digest.Add(F.RestartTeam);
    Digest.Add(F.bCentreJumpStripsOpen);
    Digest.Add(F.RestartStepsLeft);
    Digest.Add(F.PriorityStepsLeft);
    Digest.Add(F.CampExitPhase);
    if (F.CampExitPhase == 2)
    {
        Digest.Add(F.CampExitAt); Digest.Add(F.CampExitTick); Digest.Add(F.CampExitHeight); Digest.Add(F.CampExitYaw); Digest.Add(F.CampExitFlight);
    }
    Digest.Add(F.SecondsLeft); Digest.Add(F.bGoldenGoal); Digest.Add(F.bPractice); Digest.Add(F.FinishedAtTick);
    UE_LOG(LogTemp, Display, TEXT("Skirmball snapshot tick=%u digest=%u"),F.Tick,Digest.Get());
}
#endif
