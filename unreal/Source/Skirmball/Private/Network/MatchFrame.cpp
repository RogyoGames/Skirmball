#include "MatchFrame.h"
#include "../Match/SportMatch.h"
#include "Serialization/Archive.h"

bool FMatchFrame::ShowsResultAt(double DisplayTick) const
{
    return bFinished && DisplayTick - double(FinishedAtTick) >= Skirmball::FMatchScoreboard::CelebrationTicks;
}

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

bool BallSample(FArchive& Ar, FBallViewSample& Ball)
{
    if (!CourtPoint(Ar, Ball.At)) { return false; }
    Ar << Ball.Bearing << Ball.Rotation << Ball.Height << Ball.Carrier << Ball.Flight << Ball.Charge << Ball.Power;
    Ar.SerializeBits(&Ball.bWaiting, 1);
    return !Ar.IsError() && Ball.Carrier >= -1 && Ball.Carrier < Skirmball::FSportMatch::MaxPlayers;
}

// Each history entry references the next newer sample inside the same packet.
bool ChangedBallSample(FArchive& Ar, FBallViewSample& Sample, const FBallViewSample& Newer)
{
    enum : uint8 { Position = 1, Bearing = 2, Rotation = 4, Height = 8, Phase = 16, Power = 32 };
    uint8 Fields = 0;
    if (Ar.IsSaving())
    {
        if (Sample.At != Newer.At) { Fields |= Position; }
        if (Sample.Bearing != Newer.Bearing) { Fields |= Bearing; }
        if (Sample.Rotation != Newer.Rotation) { Fields |= Rotation; }
        if (Sample.Height != Newer.Height) { Fields |= Height; }
        if (!Sample.SamePhase(Newer)) { Fields |= Phase; }
        if (Sample.Power != Newer.Power) { Fields |= Power; }
    }
    else { Sample = Newer; }
    Ar.SerializeBits(&Fields, 6);
    if (Fields & Position)
    {
        const int64 DX = int64(Sample.At.X) - Newer.At.X, DY = int64(Sample.At.Y) - Newer.At.Y;
        bool Nearby = Ar.IsSaving() && DX >= -128 && DX <= 127 && DY >= -128 && DY <= 127;
        Ar.SerializeBits(&Nearby, 1);
        if (Nearby)
        {
            int8 X = Ar.IsSaving() ? int8(DX) : 0, Y = Ar.IsSaving() ? int8(DY) : 0;
            Ar << X << Y;
            if (Ar.IsLoading()) { Sample.At = Newer.At + FIntPoint(X, Y); }
            if (Sample.At.X < MIN_int16 || Sample.At.X > MAX_int16 || Sample.At.Y < MIN_int16 || Sample.At.Y > MAX_int16) { return false; }
        }
        else if (!CourtPoint(Ar, Sample.At)) { return false; }
    }
    if (Fields & Bearing) { Ar << Sample.Bearing; }
    if (Fields & Rotation) { Ar << Sample.Rotation; }
    if (Fields & Height) { Ar << Sample.Height; }
    if (Fields & Phase)
    {
        Ar << Sample.Carrier << Sample.Flight << Sample.Charge;
        Ar.SerializeBits(&Sample.bWaiting, 1);
    }
    if (Fields & Power) { Ar << Sample.Power; }
    return Fields != 0 && !Ar.IsError() && Sample.Carrier >= -1 && Sample.Carrier < Skirmball::FSportMatch::MaxPlayers;
}

// Birth times are modulo 65536 on both clocks. Old and future stamps retain all sixteen bits.
void BirthStep(FArchive& Ar, uint32 Tick, uint16& Born)
{
    uint16 Age = uint16(uint16(Tick) - Born);
    bool Recent = Ar.IsSaving() && Age < 128;
    Ar.SerializeBits(&Recent, 1);
    if (Recent)
    {
        Ar.SerializeBits(&Age, 7);
        if (Ar.IsLoading()) { Born = uint16(uint16(Tick) - (Age & 127)); }
    }
    else { Ar << Born; }
}

bool BallPhaseSamples(FArchive& Ar, FMatchFrame& Frame)
{
    bool HasSamples = Ar.IsSaving() && !Frame.BallPhaseSamples.IsEmpty();
    Ar.SerializeBits(&HasSamples, 1);
    if (!HasSamples)
    {
        if (Ar.IsLoading()) { Frame.BallPhaseSamples.Reset(); }
        return !Ar.IsError();
    }
    int32 Count = Frame.BallPhaseSamples.Num();
    if (!ReadOrWriteCount(Ar, Count, FMatchFrame::PhaseHistoryTicks - FMatchFrame::PreviousBallTicks) || Count == 0 ||
        !SetFrameCount(Ar, Frame.BallPhaseSamples, Count)) { return false; }
    uint32 PreviousAge = FMatchFrame::PhaseHistoryTicks + 1;
    for (auto& Mark : Frame.BallPhaseSamples)
    {
        uint32 Age = Ar.IsSaving() ? Frame.Tick - Mark.Tick : 0;
        if (Age > FMatchFrame::PhaseHistoryTicks) { return false; }
        Ar.SerializeBits(&Age, 5);
        if (Age <= FMatchFrame::PreviousBallTicks || Age >= PreviousAge || Age > Frame.Tick || !BallSample(Ar, Mark.Ball))
        {
            return false;
        }
        if (Ar.IsLoading()) { Mark.Tick = Frame.Tick - Age; }
        PreviousAge = Age;
    }
    return true;
}

template<bool Compact>
void Gesture(FArchive& Ar, FChallengerGesture& G)
{
    Ar << G.MoveX << G.MoveY << G.Sight << G.DashAge << G.LastThrow << G.LastShot;
    Ar << G.Kind << G.Power << G.Direction << G.Effects;
    if constexpr (Compact)
    {
        uint8 Defenses = uint8((G.Shield ? 1 : 0) | (G.Reflector ? 2 : 0) | (G.Deflection ? 4 : 0));
        Ar.SerializeBits(&Defenses, 3);
        if (Defenses & 1) { Ar << G.Shield; } else if (Ar.IsLoading()) { G.Shield = 0; }
        if (Defenses & 2) { Ar << G.Reflector; } else if (Ar.IsLoading()) { G.Reflector = 0; }
        if (Defenses & 4) { Ar << G.Deflection; } else if (Ar.IsLoading()) { G.Deflection = 0; }
    }
    else { Ar << G.Shield << G.Reflector << G.Deflection; }
    Ar << G.DashHeading << G.Receiver << G.Loadout;
    Ar.SerializeBits(&G.AimKind, 2);
    if (G.AimKind == FChallengerGesture::LockedAim)
    {
        uint32 TargetId = Ar.IsSaving() ? static_cast<uint32>(G.Target) : 0u;
        Ar.SerializeIntPacked(TargetId);
        if (TargetId > MAX_int32) { Ar.SetError(); }
        G.Target = static_cast<int32>(TargetId);
    }
    else if (Ar.IsLoading()) { G.Target = -1; }
    if (G.AimKind == FChallengerGesture::ManualAim || G.AimKind == FChallengerGesture::GroundAim)
    {
        if (!CourtPoint(Ar, G.AimPoint)) { Ar.SetError(); }
    }
    else if (Ar.IsLoading()) { G.AimPoint = FIntPoint::ZeroValue; }
    if constexpr (Compact)
    {
        bool Jumping = G.CentreJumpSteps > 0;
        Ar.SerializeBits(&Jumping, 1);
        if (Jumping)
        {
            if (Ar.IsSaving() && G.CentreJumpSteps > Skirmball::FCentreJump::Duration)
            {
                Ar.SetError();
                return;
            }
            Ar.SerializeBits(&G.CentreJumpSteps, 6);
            if (G.CentreJumpSteps == 0 || G.CentreJumpSteps > Skirmball::FCentreJump::Duration)
            {
                Ar.SetError();
            }
        }
        else if (Ar.IsLoading())
        {
            G.CentreJumpSteps = 0;
        }
    }
    else if (Ar.IsLoading())
    {
        G.CentreJumpSteps = 0;
    }
    Ar.SerializeBits(&G.Boundary, 2);
    if (G.Boundary)
    {
        Ar << G.RecoilTick << G.TrailEndTick;
        if (!CourtPoint(Ar, G.RecoilStart) || !CourtPoint(Ar, G.RecoilEnd) || !CourtPoint(Ar, G.RecoilContact)) { Ar.SetError(); }
    }
    if (G.Effects & 64)
    {
        Ar << G.KnockoutTick << G.KnockoutHeading;
        if (!CourtPoint(Ar, G.KnockoutAt)) { Ar.SetError(); }
    }
    else if (Ar.IsLoading()) { G.KnockoutTick = 0; }
    bool HasReserveChange = G.HealDose != Skirmball::FPersonalCapacity::HealCapacity || G.HealMount || G.FieldReserve != 255;
    Ar.SerializeBits(&HasReserveChange, 1);
    if (HasReserveChange) { Ar << G.HealDose << G.HealMount << G.FieldReserve; }
    else if (Ar.IsLoading()) { G.HealDose = Skirmball::FPersonalCapacity::HealCapacity; G.HealMount = 0; G.FieldReserve = 255; }
    if (G.HasBallContact())
    {
        if (!CourtPoint(Ar, G.Contact)) { Ar.SetError(); }
        Ar << G.ContactYaw;
    }
    else if (Ar.IsLoading()) { G.Contact = FIntPoint::ZeroValue; G.ContactYaw = 0; }
}

// Each snapshot carries its own projectile palette. Direction, position and fade stay per projectile.
struct FShotPalette
{
    static constexpr int32 Capacity = 8;
    uint32 Entries[Capacity]{};
    int32 Count = 0;

    void Transfer(FArchive& Ar, FShotAppearance& Shot)
    {
        const auto Key = [&Shot]() {
            return uint32(uint8(Shot.Team)) | (uint32(Shot.Style) << 8) | (uint32(Shot.Radius) << 16);
        };
        uint32 Index = 0;
        if (Ar.IsSaving())
        {
            const uint32 Value = Key();
            while (Index < uint32(Count) && Entries[Index] != Value) { ++Index; }
        }
        if (Count) { Ar.SerializeInt(Index, Count + 1); }
        if (Ar.IsError() || Index > uint32(Count)) { Ar.SetError(); return; }
        if (Index == uint32(Count))
        {
            Ar << Shot.Team << Shot.Style << Shot.Radius;
            if (Count < Capacity) { Entries[Count++] = Key(); }
        }
        else
        {
            const uint32 Value = Entries[Index];
            Shot.Team = int8(uint8(Value));
            Shot.Style = uint8(Value >> 8);
            Shot.Radius = uint8(Value >> 16);
        }
    }
};

void ProjectileIdentity(FArchive& Ar, uint32 Tick, FShotAppearance& Shot, const FShotAppearance* Previous)
{
    bool Consecutive = Ar.IsSaving() && Previous && Shot.Id == Previous->Id + 1u;
    bool SameBirth = Ar.IsSaving() && Previous && Shot.Born == Previous->Born;
    if (Previous)
    {
        Ar.SerializeBits(&Consecutive, 1);
        Ar.SerializeBits(&SameBirth, 1);
    }
    if (Consecutive) { Shot.Id = Previous->Id + 1u; }
    else { Ar.SerializeIntPacked(Shot.Id); }
    if (SameBirth) { Shot.Born = Previous->Born; }
    else { BirthStep(Ar, Tick, Shot.Born); }
}

template<bool Compact>
bool RescueScan(FArchive& Ar, FRobotAppearance& View, uint32 Tick)
{
    constexpr auto MaxStep = Skirmball::FAmbulanceMission::ScanRuleSteps;
    if constexpr (Compact)
    {
        static_assert(MaxStep < (1 << 6));
        if (Ar.IsSaving() && (View.ScanStep > MaxStep || View.ScanBearing >= FRobotAppearance::ScanBearingUnits)) { return false; }
        Ar.SerializeBits(&View.ScanStep, 6);
        Ar.SerializeBits(&View.ScanBearing, FRobotAppearance::ScanBearingBits);
    }
    else
    {
        // The layout-21 reference captured a whole referee tick and an eight-bit heading.
        constexpr int BearingShift = FRobotAppearance::ScanBearingBits - 8;
        uint16 Start = uint16(Tick - (View.ScanStep + 1) / 2);
        uint8 Direction = uint8((View.ScanBearing + (1 << (BearingShift - 1))) >> BearingShift);
        Ar << Start << Direction;
        if (Ar.IsLoading())
        {
            const uint16 Age = uint16(Tick - Start);
            if (Age > MaxStep / 2) { return false; }
            View.ScanStep = uint8(Age * 2);
            View.ScanBearing = uint16(Direction) << BearingShift;
        }
    }
    return !Ar.IsError() && View.ScanStep <= MaxStep && CourtPoint(Ar, View.ScanTarget);
}

template<bool Compact>
bool Transfer(FArchive& Ar, FMatchFrame& F)
{
    Ar.SerializeIntPacked(F.Tick);
    Ar.SerializeIntPacked(F.LastGoal);
    Ar << F.LastScorer << F.GoalY << F.SoldHome << F.SoldAway << F.GateMask;
    Ar.SerializeBits(&F.StockCycle, 3);
    Ar << F.StockChangedTick;
    Ar << F.BallHeight << F.BallFlight << F.BallLaunchTick << F.BallBearing << F.BallRotation << F.BallCharge << F.ChargePower;
    Ar.SerializeBits(&F.bWaitingForKickoff, 1);
    Ar << F.RestartTeam;
    if constexpr (Compact)
    {
        Ar.SerializeBits(&F.bReturnPropulsorsOpen, 1);
    }
    else if (Ar.IsLoading())
    {
        F.bReturnPropulsorsOpen = false;
    }
    if (!F.bWaitingForKickoff && F.RestartTeam >= 0) { Ar << F.PriorityStepsLeft; }
    else if (Ar.IsLoading()) { F.PriorityStepsLeft = 0; }
    Ar.SerializeBits(&F.CampExitPhase, 2);
    if (F.CampExitPhase > 2) { return false; }
    if (F.CampExitPhase == 2)
    {
        if (!CourtPoint(Ar, F.CampExitAt)) { return false; }
        Ar << F.CampExitTick << F.CampExitHeight << F.CampExitYaw << F.CampExitFlight;
    }
    if (F.bWaitingForKickoff) { Ar << F.RestartStepsLeft; }
    else if (Ar.IsLoading()) { F.RestartStepsLeft = 0; }
    Ar << F.Carrier << F.HomeSize;
    Ar.SerializeIntPacked(F.Home);
    Ar.SerializeIntPacked(F.Away);
    Ar.SerializeBits(&F.bFinished, 1);
    Ar.SerializeBits(&F.bGoldenGoal, 1);
    Ar.SerializeBits(&F.bPractice, 1);
    uint32 SecondsLeft = F.SecondsLeft;
    Ar.SerializeInt(SecondsLeft, Skirmball::FMatchScoreboard::RegulationSeconds + 1);
    if (Ar.IsLoading()) { F.SecondsLeft = static_cast<uint16>(SecondsLeft); }
    if (F.bFinished)
    {
        Ar.SerializeIntPacked(F.FinishedAtTick);
        if constexpr (Compact) { Ar.SerializeBits(&F.bWonByGoalLimit, 1); }
        else if (Ar.IsLoading())
        {
            F.bWonByGoalLimit = !F.bGoldenGoal && FMath::Max(F.Home, F.Away) >= Skirmball::FMatchScoreboard::GoalLimit;
        }
    }
    else if (Ar.IsLoading())
    {
        F.FinishedAtTick = 0;
        F.bWonByGoalLimit = false;
    }
    if (!CourtPoint(Ar, F.Ball)) { return false; }

    int32 HistoryCount = F.BallHistory.Num();
    if (!ReadOrWriteCount(Ar, HistoryCount, FMatchFrame::PreviousBallTicks) || !SetFrameCount(Ar, F.BallHistory, HistoryCount)) { return false; }
    // A stationary ball costs one bit per preceding tick. Moving samples keep centimetre precision.
    FBallViewSample Previous = F.CurrentBall();
    for (int32 I = HistoryCount - 1; I >= 0; --I)
    {
        auto& B = F.BallHistory[I];
        bool Same = Ar.IsSaving() && B.At == Previous.At && B.Bearing == Previous.Bearing && B.Rotation == Previous.Rotation &&
            B.Height == Previous.Height && B.Carrier == Previous.Carrier && B.Flight == Previous.Flight &&
            B.Charge == Previous.Charge && B.Power == Previous.Power && B.bWaiting == Previous.bWaiting;
        Ar.SerializeBits(&Same, 1);
        if (Same) { if (Ar.IsLoading()) { B = Previous; } }
        else if constexpr (Compact)
        {
            if (!ChangedBallSample(Ar, B, Previous)) { return false; }
        }
        else
        {
            if (!BallSample(Ar, B)) { return false; }
        }
        Previous = B;
    }

    if (!BallPhaseSamples(Ar, F)) { return false; }
    int32 Seats = F.Players.Num();
    if (!ReadOrWriteCount(Ar, Seats, Skirmball::FSportMatch::MaxPlayers) ||
        !SetFrameCount(Ar, F.Players, Seats) || !SetFrameCount(Ar, F.Status, Seats) ||
        !SetFrameCount(Ar, F.Heading, Seats) || !SetFrameCount(Ar, F.Pose, Seats) ||
        !SetFrameCount(Ar, F.Velocities, Seats) || !SetFrameCount(Ar, F.Equipment, Seats) ||
        !SetFrameCount(Ar, F.Gestures, Seats)) { return false; }
    const auto SeatOrNone = [&](int8& Seat) {
        uint32 Value = Ar.IsSaving() ? static_cast<uint32>(Seat + 1) : 0;
        if (Value > uint32(Seats)) { return false; }
        // An empty roster has exactly one legal reference, the absent seat, and needs zero wire bits.
        if (Seats > 0) { Ar.SerializeInt(Value, uint32(Seats) + 1); }
        if (Ar.IsError() || Value > uint32(Seats)) { return false; }
        if (Ar.IsLoading()) { Seat = static_cast<int8>(Value) - 1; }
        return true;
    };
    if (!SeatOrNone(F.LeadingDefender)) { return false; }
    if (F.LastScorer >= 0)
    {
        if (!SeatOrNone(F.GoalFinisher) || !SeatOrNone(F.GoalAssistant)) { return false; }
    }
    else if (Ar.IsLoading()) { F.GoalFinisher = F.GoalAssistant = -1; }
    for (int32 I = 0; I < Seats; ++I)
    {
        if (!CourtPoint(Ar, F.Players[I]) || !CourtPoint(Ar, F.Velocities[I])) { return false; }
        Ar << F.Status[I] << F.Heading[I] << F.Pose[I] << F.Equipment[I];
        auto& View = F.Gestures[I];
        Gesture<Compact>(Ar, View);
        if (F.Pose[I] & 4)
        {
            static_assert(Skirmball::FLoadout::StartingBudget < 16);
            uint8 Shop = Ar.IsSaving() ? static_cast<uint8>(View.LockerCredits | ((View.LockerStation + 1) << 4)) : 0;
            Ar << Shop;
            if (Ar.IsLoading())
            {
                View.LockerCredits = Shop & 15;
                View.LockerStation = static_cast<int8>((Shop >> 4) - 1);
                const int Count = I < F.HomeSize ? F.HomeSize : Seats - F.HomeSize;
                if (View.LockerStation >= Count * 2) { return false; }
            }
        }
        else if (Ar.IsLoading())
        {
            View.LockerCredits = 0;
            View.LockerStation = -1;
        }
    }

    if (!SetFrameCount(Ar, F.Results, F.bFinished ? Seats : 0)) { return false; }
    for (auto& Row : F.Results)
    {
        Ar.SerializeIntPacked(Row.Goals);
        Ar.SerializeIntPacked(Row.Assists);
        Ar.SerializeIntPacked(Row.Saves);
        Ar.SerializeIntPacked(Row.Steals);
        Ar.SerializeIntPacked(Row.OpponentsKnockedOut);
        Ar.SerializeIntPacked(Row.TimesKnockedOut);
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
        Ar << View.Role << View.Pose << View.Direction << View.StartTick << View.ActionTick;
        using Skirmball::EFleetRole;
        switch (static_cast<EFleetRole>(View.Role))
        {
        case EFleetRole::Rapid: Ar << View.Aim; break;
        case EFleetRole::Heavy: Ar << View.Aim << View.Travel << View.RightTrack; break;
        case EFleetRole::Artillery: Ar << View.Aim << View.WeaponPose; break;
        case EFleetRole::Barricade: Ar << View.WeaponPose << View.Travel; break;
        case EFleetRole::Cleaner:
        case EFleetRole::Diffuser: Ar << View.WeaponPose; break;
        case EFleetRole::Carrier: Ar << View.FieldTick; break;
        default: break;
        }
        if (View.Role == static_cast<uint8>(Skirmball::EFleetRole::Ambulance))
        {
            Ar.SerializeBits(&View.RescuePhase, 3);
            Ar.SerializeBits(&View.Passenger, 3);
            if (View.RescuePhase > static_cast<uint8>(Skirmball::ERescuePhase::Exit) || View.Passenger >= Seats) { return false; }
            if (View.IsScanning() && !RescueScan<Compact>(Ar, View, F.Tick)) { return false; }
        }
        Ar.SerializeIntPacked(View.Id);
    }

    int32 Shots = F.Shots.Num();
    if (!ReadOrWriteCount(Ar, Shots, 2 * Skirmball::FSportMatch::MaxShots) ||
        !SetFrameCount(Ar, F.Shots, Shots) || !SetFrameCount(Ar, F.ShotViews, Shots)) { return false; }
    FShotPalette Palette;
    for (int I = 0; I < Shots; ++I)
    {
        if (!CourtPoint(Ar, F.Shots[I])) { return false; }
        auto& View = F.ShotViews[I];
        if constexpr (Compact)
        {
            ProjectileIdentity(Ar, F.Tick, View, I ? &F.ShotViews[I - 1] : nullptr);
            Palette.Transfer(Ar, View);
            Ar << View.Direction;
        }
        else
        {
            Ar.SerializeIntPacked(View.Id);
            Ar << View.Born << View.Team << View.Style << View.Direction << View.Radius;
        }
        if (View.Style == 1)
        {
            Ar << View.LifeMs;
            if (!View.LifeMs || !CourtPoint(Ar, View.Landing)) { return false; }
        }
        bool Fading = Ar.IsSaving() && View.Fade != 255;
        Ar.SerializeBits(&Fading, 1);
        if (Fading) { Ar << View.Fade; }
        else if (Ar.IsLoading()) { View.Fade = 255; }
    }
    int32 Cues = F.Cues.Num();
    if (!ReadOrWriteCount(Ar, Cues, 512 + 64 + Skirmball::FStadiumFleet::Capacity + Skirmball::FSportMatch::MaxPlayers) || !SetFrameCount(Ar, F.Cues, Cues)) { return false; }
    for (auto& Cue : F.Cues)
    {
        if (!CourtPoint(Ar, Cue.At)) { return false; }
        if constexpr (Compact)
        {
            if (Ar.IsSaving() && Cue.Kind > FCourtCue::SurfaceContact) { return false; }
            Ar.SerializeBits(&Cue.Kind, 4);
            BirthStep(Ar, F.Tick, Cue.Born);
        }
        else { Ar << Cue.Kind << Cue.Born; }
        Ar << Cue.Radius << Cue.Value;
        if (Cue.Kind > FCourtCue::SurfaceContact) { return false; }
        if (Cue.Kind == FCourtCue::ArtilleryWarning)
        {
            Ar << Cue.DurationMs;
            if (!Cue.DurationMs || !CourtPoint(Ar, Cue.Origin)) { return false; }
        }
        if ((Cue.Kind == FCourtCue::ArtilleryWarning || Cue.Kind == FCourtCue::ArtilleryLanding) && Cue.Value >= 3) { return false; }
        if (Cue.Kind == FCourtCue::SurfaceContact) { Ar << Cue.SurfaceTeam; }
        if (Cue.Kind == FCourtCue::Wreck)
        {
            if (Cue.Value >= 16 || Cue.WreckModel() >= 7) { return false; }
            Ar.SerializeIntPacked(Cue.WreckId);
            Ar << Cue.Cleaning;
            if (Cue.HasWreckAnimation() && !CourtPoint(Ar, Cue.WreckImpact)) { return false; }
        }
    }
    int32 Emitters = F.Emitters.Num();
    if (!ReadOrWriteCount(Ar, Emitters, 3 * Skirmball::FSportMatch::MaxPlayers) || !SetFrameCount(Ar, F.Emitters, Emitters)) { return false; }
    for (auto& E : F.Emitters)
    {
        if (!CourtPoint(Ar, E.At)) { return false; }
        Ar << E.Born << E.Owner << E.Flags << E.Direction << E.Cooldown << E.Flight << E.Settling;
    }
    return !Ar.IsError();
}
}

FBallViewSample FMatchFrame::CurrentBall() const
{
    return {Ball, BallBearing, BallRotation, BallHeight, Carrier, BallFlight, BallCharge, ChargePower, bWaitingForKickoff};
}

bool FRobotAppearance::IsScanning() const
{
    return Role == static_cast<uint8>(Skirmball::EFleetRole::Ambulance) &&
        (RescuePhase == static_cast<uint8>(Skirmball::ERescuePhase::Pickup) ||
         RescuePhase == static_cast<uint8>(Skirmball::ERescuePhase::Delivery));
}

float FRobotAppearance::ScanProgress(double RefereeTicksAfterSample) const
{
    constexpr double RulesPerTick = Skirmball::FSportMatch::StepSeconds / Skirmball::FSportMatch::RuleSeconds;
    return float(FMath::Clamp((ScanStep + RefereeTicksAfterSample * RulesPerTick) /
        Skirmball::FAmbulanceMission::ScanRuleSteps, 0., 1.));
}

bool FMatchFrame::SerializeState(FArchive& Ar)
{
    return Transfer<true>(Ar, *this);
}

#if WITH_DEV_AUTOMATION_TESTS
bool FMatchFrame::SerializeReferenceState(FArchive& Ar)
{
    return Transfer<false>(Ar, *this);
}
#endif
