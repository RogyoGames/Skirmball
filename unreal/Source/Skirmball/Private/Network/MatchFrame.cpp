#include "MatchState.h"
#include "../Match/SportMatch.h"
#include "Serialization/Archive.h"

namespace
{
// Only the referee writes frames. A bounded count is checked before any array allocation.
bool ReadOrWriteCount(FArchive& Ar, int32& Count, uint32 Maximum)
{
    uint32 Wire = Ar.IsSaving() ? static_cast<uint32>(Count) : 0;
    if (Wire > Maximum) { return false; }
    Ar.SerializeInt(Wire, Maximum + 1);
    if (Ar.IsError() || Wire > Maximum) { return false; }
    Count = static_cast<int32>(Wire);
    return true;
}

template <typename T>
bool SetFrameCount(FArchive& Ar, TArray<T>& Items, int32 Count)
{
    if (Ar.IsLoading()) { Items.SetNum(Count); }
    return Items.Num() == Count;
}

bool CourtPoint(FArchive& Ar, FIntPoint& Point)
{
    if (Ar.IsSaving() && (Point.X < MIN_int16 || Point.X > MAX_int16 || Point.Y < MIN_int16 || Point.Y > MAX_int16))
    {
        return false;
    }
    int16 X = Ar.IsSaving() ? static_cast<int16>(Point.X) : 0;
    int16 Y = Ar.IsSaving() ? static_cast<int16>(Point.Y) : 0;
    Ar << X << Y;
    if (Ar.IsLoading()) { Point = {X,Y}; }
    return !Ar.IsError();
}

void Gesture(FArchive& Ar, FChallengerGesture& G)
{
    Ar << G.MoveX << G.MoveY << G.Sight << G.DashAge << G.LastThrow << G.LastShot;
    Ar << G.Kind << G.Power << G.Direction << G.Effects;
    Ar << G.Shield << G.Reflector << G.Deflection;
}

bool Transfer(FArchive& Ar, FMatchFrame& F)
{
    Ar.SerializeIntPacked(F.Tick);
    Ar.SerializeIntPacked(F.LastGoal);
    Ar << F.LastScorer << F.GoalY << F.SoldHome << F.SoldAway << F.GateMask;
    Ar << F.BallHeight << F.BallFlight << F.BallLaunchTick << F.BallBearing << F.BallCharge << F.ChargePower;
    Ar << F.Carrier << F.HomeSize << F.Home << F.Away;
    if (!CourtPoint(Ar, F.Ball)) { return false; }

    int32 Seats = F.Players.Num();
    if (!ReadOrWriteCount(Ar, Seats, Skirmball::FSportMatch::MaxPlayers) ||
        !SetFrameCount(Ar, F.Players, Seats) || !SetFrameCount(Ar, F.Status, Seats) ||
        !SetFrameCount(Ar, F.Heading, Seats) || !SetFrameCount(Ar, F.Pose, Seats) ||
        !SetFrameCount(Ar, F.Velocities, Seats) || !SetFrameCount(Ar, F.Equipment, Seats) ||
        !SetFrameCount(Ar, F.Gestures, Seats)) { return false; }
    for (int32 I = 0; I < Seats; ++I)
    {
        if (!CourtPoint(Ar, F.Players[I]) || !CourtPoint(Ar, F.Velocities[I])) { return false; }
        Ar << F.Status[I] << F.Heading[I] << F.Pose[I] << F.Equipment[I];
        Gesture(Ar, F.Gestures[I]);
    }

    int32 ReceiptCount = F.Receipts.Num();
    if (!ReadOrWriteCount(Ar, ReceiptCount, Skirmball::FSportMatch::MaxPlayers) ||
        !SetFrameCount(Ar, F.Receipts, ReceiptCount)) { return false; }
    for (auto& Receipt : F.Receipts) { Ar.SerializeIntPacked(Receipt); }

    int32 Robots = F.Robots.Num();
    if (!ReadOrWriteCount(Ar, Robots, Skirmball::FStadiumFleet::Capacity) ||
        !SetFrameCount(Ar, F.Robots, Robots) || !SetFrameCount(Ar, F.RobotViews, Robots)) { return false; }
    for (int32 I = 0; I < Robots; ++I)
    {
        if (!CourtPoint(Ar, F.Robots[I])) { return false; }
        auto& View = F.RobotViews[I];
        Ar << View.Role << View.Pose << View.Direction << View.StartTick;
    }

    int32 Shots = F.Shots.Num();
    if (!ReadOrWriteCount(Ar, Shots, Skirmball::FSportMatch::MaxShots) ||
        !SetFrameCount(Ar, F.Shots, Shots)) { return false; }
    for (auto& Point : F.Shots) { if (!CourtPoint(Ar, Point)) { return false; } }
    return !Ar.IsError();
}
}

bool FMatchFrame::NetSerialize(FArchive& Ar, UPackageMap*, bool& Success)
{
    // One complete referee tick is the replication unit. The engine can drop a frame
    // without publishing a mix of the new tick and properties from an older one.
    if (Ar.IsLoading())
    {
        // Reuse storage between receives. An incomplete frame never becomes visible to consumers.
        static thread_local FMatchFrame Staged;
        Success = Transfer(Ar, Staged);
        if (Success) { Swap(*this, Staged); }
    }
    else
    {
        Success = Transfer(Ar, *this);
    }
    if (!Success) { Ar.SetError(); }
    return true;
}
