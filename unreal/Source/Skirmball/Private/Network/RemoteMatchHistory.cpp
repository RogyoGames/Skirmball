#include "RemoteMatchHistory.h"
#include "../Match/SportCourt.h"

namespace
{
constexpr double MaxCoastTicks = 6.;
constexpr double CorrectionTicks = 4.;

bool CanCoast(const FMatchFrame& Frame, int Seat)
{
    return Frame.Velocities.IsValidIndex(Seat) && Frame.Pose.IsValidIndex(Seat) && Frame.Gestures.IsValidIndex(Seat)
        && (Frame.Pose[Seat] & (1 | 4 | 32)) == 0 && (Frame.Gestures[Seat].Effects & 64) == 0
        && Frame.Carrier != Seat && !Frame.bWaitingForKickoff;
}

Skirmball::FPoint Direction(float Radians)
{
    return {FMath::Cos(Radians), FMath::Sin(Radians)};
}

Skirmball::FChallengerPose ReadPose(const FMatchFrame& Frame, int Seat)
{
    const auto& Gesture = Frame.Gestures[Seat];
    const auto& At = Frame.Players[Seat];
    const uint8 Flags = Frame.Pose[Seat];
    return {{At.X * .01f, At.Y * .01f}, Direction(Frame.Heading[Seat] * .0001f),
            Direction(Gesture.Sight * .0001f), {Gesture.MoveX / 127.f, Gesture.MoveY / 127.f},
            Gesture.DashAge * (19.f / 255.f), bool(Flags & 1), bool(Gesture.Effects & 1),
            bool(Flags & 16), bool(Flags & 8)};
}

FVector2D Position(FIntPoint A, FIntPoint B, float Fraction)
{
    return FMath::Lerp(FVector2D(A), FVector2D(B), double(Fraction)) * .01;
}

template<typename Appearance>
int NextIndex(const TArray<Appearance>& Next, int Index, uint32 Id, const TMap<uint32, int32>* Lookup)
{
    if (Next.IsValidIndex(Index) && Next[Index].Id == Id) { return Index; }
    const int32* Found = Lookup ? Lookup->Find(Id) : nullptr;
    return Found ? *Found : INDEX_NONE;
}
}

Skirmball::FChallengerPose FMatchView::Player(int Seat) const
{
    const auto A = ReadPose(From, Seat);
    if (!To.Players.IsValidIndex(Seat) || (From.Pose[Seat] & 4) != (To.Pose[Seat] & 4)
        || (From.Gestures[Seat].Effects & 64) != (To.Gestures[Seat].Effects & 64)
        || From.LastGoal != To.LastGoal) { return A; }
    const auto B = ReadPose(To, Seat);
    if ((A.Position - B.Position).LengthSquared() > 16.f) { return A; }
    auto Pose = Skirmball::FChallengerPose::Sample(A, B, Fraction);
    if (!CanCoast(From, Seat)) { return Pose; }
    Skirmball::FPoint Offset;
    if (From.Tick == To.Tick && MotionTick > Tick)
    {
        // Start at the referee velocity, then brake. Total travel is bounded by two ticks of that velocity.
        const double Lead = MotionTick - Tick;
        const double TravelTicks = Lead <= 1. ? Lead : 2. - FMath::Exp(1. - Lead);
        const auto Velocity = From.Velocities[Seat];
        Offset = {float(Velocity.X * TravelTicks / 6000.), float(Velocity.Y * TravelTicks / 6000.)};
    }
    if (Recoveries.IsValidIndex(Seat))
    {
        const auto& Recovery = Recoveries[Seat];
        const double Age = Tick - Recovery.StartTick;
        if (Recovery.StartTick >= 0. && Recovery.Goal == From.LastGoal && Age >= 0. && Age < CorrectionTicks)
        {
            Offset = Offset + Recovery.Offset * float(1. - FMath::SmoothStep(0., CorrectionTicks, Age));
        }
    }
    if (Offset.LengthSquared() > 0.f)
    {
        Pose.Position = Skirmball::FSportCourt::Constrain(Pose.Position + Offset, .49f);
    }
    return Pose;
}

FPresentedMatchBall FMatchView::SampleBall() const
{
    // Use the nearest real ball samples on either side of playback, including samples recovered in a later packet.
    const double StartOfHistory = double(To.Tick) - To.BallHistory.Num();
    auto At = [&](uint32 T)
    {
        if (T == To.Tick) { return To.CurrentBall(); }
        if (double(T) >= StartOfHistory && T < To.Tick) { return To.BallHistory[int(double(T) - StartOfHistory)]; }
        return From.CurrentBall();
    };
    const double FirstKnown = FMath::Max(double(From.Tick), StartOfHistory);
    const uint32 Left = Tick < FirstKnown ? From.Tick : uint32(FMath::FloorToDouble(Tick));
    const uint32 Right = Tick < FirstKnown ? uint32(FirstKnown) : FMath::Min(Left + 1, To.Tick);
    const auto A = At(Left);
    const auto B = At(Right);
    const float FractionalTick = Right > Left ? float((Tick - Left) / (Right - Left)) : 0.f;
    const bool SamePhase = A.Carrier == B.Carrier && A.bWaiting == B.bWaiting;
    const float Blend = SamePhase ? FractionalTick : 0.f;
    const float Yaw = A.Rotation * .01f;
    return {A, Position(A.At, B.At, Blend), FMath::Lerp(float(A.Height), float(B.Height), Blend) * .01f,
        Yaw + FMath::FindDeltaAngleDegrees(Yaw, B.Rotation * .01f) * Blend,
        FMath::Lerp(float(A.Power), float(B.Power), SamePhase && A.Charge == B.Charge ? Blend : 0.f) / 255.f};
}

FVector2D FMatchView::RobotPosition(int Index) const
{
    const int Next = NextIndex(To.RobotViews, Index, From.RobotViews[Index].Id, NextRobots);
    return Position(From.Robots[Index], Next >= 0 ? To.Robots[Next] : From.Robots[Index], Fraction);
}

float FMatchView::RobotDegrees(int Index) const
{
    const int Next = NextIndex(To.RobotViews, Index, From.RobotViews[Index].Id, NextRobots);
    const float A = From.RobotViews[Index].Direction * (360.f / 256.f);
    return Next < 0 ? A : A + FMath::FindDeltaAngleDegrees(A, To.RobotViews[Next].Direction * (360.f / 256.f)) * Fraction;
}

FVector2D FMatchView::ShotPosition(int Index) const
{
    const int Next = NextIndex(To.ShotViews, Index, From.ShotViews[Index].Id, NextShots);
    return Position(From.Shots[Index], Next >= 0 ? To.Shots[Next] : From.Shots[Index], Fraction);
}

float FMatchView::Age(uint16 EventTick) const
{
    // Short-lived events may be scheduled in the near future (a throwing wind-up).
    return float(int16(uint16(From.Tick) - EventTick) + (Tick - From.Tick)) / 60.f;
}

void FRemoteMatchHistory::Receive(const FMatchFrame& Frame, double Now)
{
    if (!Entries.Num()) { Entries.SetNum(Capacity); }
    TArray<TOptional<Skirmball::FPoint>, TInlineAllocator<8>> PriorPositions;
    if (Count)
    {
        const uint32 Newest = At(Count - 1).Frame.Tick;
        if (Frame.Tick <= Newest) { return; }
        if (Now - LastReceive > .5 || Frame.Tick - Newest > 30)
        {
            Count = 0;
            First = 0;
        }
        else
        {
            const double Gap = (Now - LastReceive) * 60.;
            if (LocomotionTick > Newest && PlayTick >= Newest)
            {
                const auto Prior = ViewAt(Frame, PlayTick, LocomotionTick);
                if (Prior.From.LastGoal == Frame.LastGoal)
                {
                    for (int Seat = 0; Seat < Prior.From.Players.Num(); ++Seat)
                    {
                        auto& PriorPosition = PriorPositions.AddDefaulted_GetRef();
                        if (CanCoast(Prior.From, Seat)) { PriorPosition = Prior.Player(Seat).Position; }
                    }
                }
            }
            PacketSpacing = FMath::Lerp(PacketSpacing, double(Frame.Tick - Newest), .06);
            LateMargin = FMath::Max(LateMargin * .98, Gap - PacketSpacing);
        }
    }
    if (!Count)
    {
        LocomotionTick = PlayTick = Frame.Tick;
        LastSample = Now;
        bPlaying = false;
        PacketSpacing = 1.;
        LateMargin = 0.;
        Recoveries.Reset();
    }
    if (Count == Capacity) { First = (First + 1) % Capacity; --Count; }
    auto& Entry = Entries[(First + Count++) % Capacity];
    Entry.Frame = Frame;
    Entry.Robots.Reset();
    Entry.Shots.Reset();
    for (int I = 0; I < Frame.RobotViews.Num(); ++I) { Entry.Robots.Add(Frame.RobotViews[I].Id, I); }
    for (int I = 0; I < Frame.ShotViews.Num(); ++I) { Entry.Shots.Add(Frame.ShotViews[I].Id, I); }
    if (!PriorPositions.IsEmpty())
    {
        Recoveries.Reset();
        const auto Updated = ViewAt(Frame, PlayTick, LocomotionTick);
        Recoveries.SetNum(Frame.Players.Num());
        for (int Seat = 0; Seat < FMath::Min(PriorPositions.Num(), Frame.Players.Num()); ++Seat)
        {
            if (!PriorPositions[Seat].IsSet() || !CanCoast(Updated.From, Seat) || !CanCoast(Frame, Seat)) { continue; }
            const auto Error = PriorPositions[Seat].GetValue() - Updated.Player(Seat).Position;
            if (Error.LengthSquared() < 1.f)
            {
                Recoveries[Seat] = {Error, PlayTick, Frame.LastGoal};
            }
        }
    }
    LastReceive = Now;
}

FMatchView FRemoteMatchHistory::Sample(const FMatchFrame& AuthorityOrEmpty, double Now)
{
    if (!Count) { return {AuthorityOrEmpty, AuthorityOrEmpty, double(AuthorityOrEmpty.Tick), 0.f}; }
    const double Newest = At(Count - 1).Frame.Tick;
    const double ExtraReserve = FMath::Min(2., LateMargin * .45);
    const double Target = FMath::Clamp(PacketSpacing + LateMargin + .75 + ExtraReserve, 2., 11.);
    const double Delta = FMath::Max(0., Now - LastSample);
    LastSample = Now;
    if (bPlaying)
    {
        const double Rate = FMath::Clamp(1. + (Newest - PlayTick - Target) * .045, .85, 1.15);
        const double Advance = Delta * 60. * Rate;
        const double PreviousTick = PlayTick;
        PlayTick = FMath::Clamp(PreviousTick + Advance, double(At(0).Frame.Tick), Newest);
        if (PreviousTick + Advance >= Newest)
        {
            LocomotionTick = FMath::Clamp(LocomotionTick + Advance, PlayTick, Newest + MaxCoastTicks);
        }
        else
        {
            // Recover the independent gait clock without skipping a confirmed ball or combat frame.
            const double Lead = FMath::Max(0., LocomotionTick - PreviousTick);
            LocomotionTick = PlayTick + FMath::Max(0., Lead - (PlayTick - PreviousTick) * .4);
        }
    }
    else if (Newest - PlayTick >= Target)
    {
        bPlaying = true;
        LocomotionTick = PlayTick = Newest - Target;
    }
    while (Count > 1 && At(1).Frame.Tick <= PlayTick)
    {
        First = (First + 1) % Capacity;
        --Count;
    }
    return ViewAt(AuthorityOrEmpty, PlayTick, LocomotionTick);
}

FMatchView FRemoteMatchHistory::ViewAt(const FMatchFrame& AuthorityOrEmpty, double Tick, double DrawingTick) const
{
    if (!Count) { return {AuthorityOrEmpty, AuthorityOrEmpty, double(AuthorityOrEmpty.Tick), 0.f}; }
    const double Newest = At(Count - 1).Frame.Tick;
    Tick = FMath::Clamp(Tick, double(At(0).Frame.Tick), Newest);
    const double MotionTick = FMath::Clamp(DrawingTick, Tick, Newest + MaxCoastTicks);
    int Lower = 0;
    while (Lower + 1 < Count && At(Lower + 1).Frame.Tick <= Tick) { ++Lower; }
    const auto& A = At(Lower);
    const auto& B = At(FMath::Min(Lower + 1, Count - 1));
    const float Fraction = A.Frame.Tick == B.Frame.Tick ? 0.f : float((Tick - A.Frame.Tick) / (B.Frame.Tick - A.Frame.Tick));
    return {A.Frame, B.Frame, Tick, Fraction, &B.Robots, &B.Shots, MotionTick, Recoveries};
}

FMatchView FRemoteMatchHistory::PrepareDrawing(const FMatchFrame& AuthorityOrEmpty, const FMatchView& Display) const
{
    if (!Count) { return Display; }
    const double Available = At(Count - 1).Frame.Tick - Display.Tick;
    // Spend only the history already available to this viewer. This does not delay playback.
    const double Ahead = FMath::Clamp(Available * .5, 0., 4.);
    return DrawingAt(AuthorityOrEmpty, Display, Display.MotionTick + Ahead);
}

FMatchView FRemoteMatchHistory::DrawingAt(const FMatchFrame& AuthorityOrEmpty, const FMatchView& Display, double MotionTick) const
{
    const double Advance = FMath::Max(0., MotionTick - Display.MotionTick);
    const double Lead = Display.MotionTick - Display.Tick;
    // During recovery the gait clock advances by 0.6 ticks per confirmed tick until the lead is gone.
    const double ConfirmedAdvance = Advance + FMath::Min(Lead, Advance * (2. / 3.));
    return ViewAt(AuthorityOrEmpty, Display.Tick + ConfirmedAdvance, MotionTick);
}
