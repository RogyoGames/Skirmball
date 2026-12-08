#include "SnapshotProbe.h"

#if !UE_BUILD_SHIPPING
#include "MatchState.h"
#include "Misc/CommandLine.h"

namespace
{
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
        Add(G.Shield); Add(G.Reflector); Add(G.Deflection); Add(G.DashHeading); Add(G.Target); Add(G.Receiver);
        if (G.Effects & 32) { Add(G.Contact); Add(G.ContactYaw); }
    }
    void Add(const FRobotAppearance& R)
    {
        Add(R.Role); Add(R.Pose); Add(R.Direction); Add(R.StartTick); Add(R.ActionTick); Add(R.Id);
    }
    void Add(const FShotAppearance& S)
    {
        Add(S.Id); Add(S.Born); Add(S.Team); Add(S.Style); Add(S.Direction); Add(S.Radius);
    }
    void Add(const FCourtCue& Cue)
    {
        Add(Cue.At); Add(Cue.Kind); Add(Cue.Born); Add(Cue.Radius); Add(Cue.Value);
    }
    void Add(const FEmitterView& E)
    {
        Add(E.At); Add(E.Born); Add(E.Owner); Add(E.Flags); Add(E.Direction); Add(E.Cooldown);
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

void RecordSnapshot(const FMatchFrame& F)
{
    static const bool Enabled = FParse::Param(FCommandLine::Get(),TEXT("SkirmballStateProbe"));
    if (!Enabled || F.Tick%5 != 0) { return; }
    static const bool InspectPreparation = FParse::Param(FCommandLine::Get(),TEXT("SkirmballPreparationProbe"));
    if (InspectPreparation && F.Players.Num() == 4 && F.Tick >= 180)
    {
        int Heavy = 0;
        for (const auto& Robot : F.RobotViews) { Heavy += Robot.Role == 0; }
        UE_LOG(LogTemp,Display,TEXT("Skirmball prepared frame tick=%u home=%u robots=%d heavy=%d aqua2=%d,%d coral2=%d,%d"),
            F.Tick,F.HomeSize,F.Robots.Num(),Heavy,F.Players[1].X,F.Players[1].Y,F.Players[3].X,F.Players[3].Y);
    }
    FSnapshotDigest Digest;
    Digest.Add(F.Tick); Digest.Add(F.Players); Digest.Add(F.Status); Digest.Add(F.Heading); Digest.Add(F.Pose);
    Digest.Add(F.Velocities); Digest.Add(F.Receipts); Digest.Add(F.Equipment); Digest.Add(F.Gestures);
    Digest.Add(F.LastGoal); Digest.Add(F.LastScorer); Digest.Add(F.GoalY); Digest.Add(F.SoldHome); Digest.Add(F.SoldAway);
    Digest.Add(F.GateMask); Digest.Add(F.BallHeight); Digest.Add(F.BallFlight); Digest.Add(F.BallLaunchTick); Digest.Add(F.bWaitingForKickoff);
    Digest.Add(F.BallBearing); Digest.Add(F.BallCharge); Digest.Add(F.ChargePower); Digest.Add(F.Robots);
    Digest.Add(F.RobotViews); Digest.Add(F.Shots); Digest.Add(F.ShotViews); Digest.Add(F.BallRotation); Digest.Add(F.Ball); Digest.Add(F.Carrier);
    Digest.Add(F.BallHistory.Num());
    for (const auto& B : F.BallHistory)
    {
        Digest.Add(B.At); Digest.Add(B.Bearing); Digest.Add(B.Rotation); Digest.Add(B.Height);
        Digest.Add(B.Carrier); Digest.Add(B.Flight); Digest.Add(B.Charge); Digest.Add(B.Power); Digest.Add(B.bWaiting);
    }
    Digest.Add(F.Cues); Digest.Add(F.Emitters);
    Digest.Add(F.HomeSize); Digest.Add(F.Home); Digest.Add(F.Away); Digest.Add(F.bFinished);
    UE_LOG(LogTemp, Display, TEXT("Skirmball snapshot tick=%u digest=%u"),F.Tick,Digest.Get());
}
#endif
