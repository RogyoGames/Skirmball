#include "RemoteMatchHistory.h"
#include "RemoteRobotMotion.h"
#include "../Match/SportCourt.h"
#include "../Match/SportMatch.h"
#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "Misc/CommandLine.h"
#endif

namespace
{
constexpr double BaseCoastTicks = 6.;
constexpr double ExtraGaitTicks = 9.;
constexpr double RefillAccelerationPerSecond = 12.;
constexpr double ShortCorrectionSeconds = 4. / 60.;
constexpr double MaximumCorrectionSeconds = .25;
constexpr float MaximumRejoinDistance = 3.f;

bool CanCoast(const FMatchFrame& Frame, int Seat)
{
    return Frame.Velocities.IsValidIndex(Seat) && Frame.Pose.IsValidIndex(Seat) && Frame.Gestures.IsValidIndex(Seat) &&
           (Frame.Pose[Seat] & (1 | 4 | 32)) == 0 && (Frame.Gestures[Seat].Effects & 64) == 0 &&
           Frame.Gestures[Seat].Boundary == 0 && Frame.Gestures[Seat].CentreJumpSteps == 0 && Frame.Carrier != Seat &&
           !Frame.bWaitingForKickoff;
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
    const auto Move =
        Gesture.CentreJumpSteps ? Skirmball::FPoint{} : Skirmball::FPoint{Gesture.MoveX / 127.f, Gesture.MoveY / 127.f};
    return {{At.X * .01f, At.Y * .01f},
            Direction(Frame.Heading[Seat] * .0001f),
            Direction(Gesture.Sight * .0001f),
            Move,
            Gesture.DashAge * (19.f / 255.f),
            bool(Flags & 1),
            bool(Gesture.Effects & 1),
            bool(Flags & 16),
            bool(Flags & 8),
            Direction(Gesture.DashHeading * (2.f * PI / 256.f)),
            Skirmball::FCentreJump::Height(Gesture.CentreJumpSteps)};
}

float JumpStepsAt(double DisplayTick, uint32 Tick, uint8 StepsLeft)
{
    if (!StepsLeft)
    {
        return 0.f;
    }
    constexpr double RulesPerTick = Skirmball::FSportMatch::StepSeconds / Skirmball::FSportMatch::RuleSeconds;
    const double Steps = StepsLeft + (double(Tick) - DisplayTick) * RulesPerTick;
    return Steps > 0. && Steps <= Skirmball::FCentreJump::Duration ? float(Steps) : 0.f;
}

FVector2D Position(FIntPoint A, FIntPoint B, float Fraction)
{
    return FMath::Lerp(FVector2D(A), FVector2D(B), double(Fraction)) * .01;
}

Skirmball::FPoint SampleRecoil(const FMatchView& View, int Seat, Skirmball::FPoint Start, Skirmball::FPoint End,
                              Skirmball::FPoint Linear)
{
    const auto& Cue = View.To.Gestures[Seat];
    if (!Cue.Boundary || View.Fraction <= 0.f || View.Fraction >= 1.f || Cue.RecoilEnd != View.To.Players[Seat]) { return Linear; }
    const double HitTick = double(View.To.Tick) - uint16(uint16(View.To.Tick) - Cue.RecoilTick);
    // A snapshot on the dated contact tick can already include one 120 Hz recoil step.
    // Its stored contact and current positions distinguish the two rule steps in that tick.
    const bool MovedOnContactTick = HitTick == View.To.Tick && Cue.RecoilStart != Cue.RecoilEnd;
    const double Hit = HitTick - (MovedOnContactTick ? .5 : 0.);
    const double Duration = int16(Cue.TrailEndTick - Cue.RecoilTick) - Skirmball::FBoundaryRecoil::TrailSeconds * 60.;
    if (Duration <= 0. || Hit > View.To.Tick || Hit + Duration < View.From.Tick) { return Linear; }
    const Skirmball::FPoint ContactPose{Cue.RecoilStart.X * .01f, Cue.RecoilStart.Y * .01f};
    if (View.Tick < Hit)
    {
        return Start + (ContactPose - Start) * float((View.Tick - View.From.Tick) / (Hit - View.From.Tick));
    }
    const double Begin = FMath::Max(Hit, double(View.From.Tick));
    const auto RemainingSquared = [Hit, Duration](double T) {
        return FMath::Square(FMath::Max(0., Hit + Duration - T));
    };
    const double Remaining = RemainingSquared(Begin);
    const double Span = Remaining - RemainingSquared(View.To.Tick);
    if (Span <= UE_SMALL_NUMBER) { return Linear; }
    const auto Origin = Hit > View.From.Tick ? ContactPose : Start;
    return Origin + (End - Origin) * float((Remaining - RemainingSquared(View.Tick)) / Span);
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
    // Locker transfers, ambulance attachment and revival can replace the player's position.
    if (!To.Players.IsValidIndex(Seat) || (From.Pose[Seat] & 4) != (To.Pose[Seat] & 4)
        || (From.Gestures[Seat].Effects & 128) != (To.Gestures[Seat].Effects & 128)) { return A; }
    const auto B = ReadPose(To, Seat);
    const auto& Previous = From.Gestures[Seat];
    const auto& Next = To.Gestures[Seat];
    if ((Previous.Effects ^ Next.Effects) & 64)
    {
        const double FallTick = double(To.Tick) - uint16(uint16(To.Tick) - Next.KnockoutTick);
        if (!(Next.Effects & 64) || FallTick <= From.Tick) { return A; }
        const Skirmball::FPoint Ground{Next.KnockoutAt.X * .01f, Next.KnockoutAt.Y * .01f};
        if (Tick < FallTick)
        {
            const float Approach = float((Tick - From.Tick) / (FallTick - From.Tick));
            auto Pose = Skirmball::FChallengerPose::Sample(A, B, Approach);
            Pose.Position = A.Position + (Ground - A.Position) * Approach;
            Pose.JumpHeight = Skirmball::FCentreJump::Height(JumpStepsAt(Tick, From.Tick, Previous.CentreJumpSteps));
            return Pose;
        }
        auto Fallen = B;
        const float Progress = To.Tick > FallTick ? float((Tick - FallTick) / (To.Tick - FallTick)) : 0.f;
        Fallen.Position = Ground + (B.Position - Ground) * Progress;
        return Fallen;
    }
    // A long gap can span a whole dash or boundary recoil. A placement within one referee tick stays discrete.
    if (To.Tick - From.Tick <= 1 && (A.Position - B.Position).LengthSquared() > 16.f) { return A; }
    auto Pose = Skirmball::FChallengerPose::Sample(A, B, Fraction);
    if (Previous.CentreJumpSteps || Next.CentreJumpSteps)
    {
        const float NextSteps = JumpStepsAt(Tick, To.Tick, Next.CentreJumpSteps);
        const float Steps = NextSteps > 0.f ? NextSteps : JumpStepsAt(Tick, From.Tick, Previous.CentreJumpSteps);
        Pose.JumpHeight = Skirmball::FCentreJump::Height(Steps);
        if (Steps > 0.f)
        {
            Pose.Move = {};
        }
        return Pose;
    }
    Pose.Position = SampleRecoil(*this, Seat, A.Position, B.Position, Pose.Position);
    if (!CanCoast(From, Seat)) { return Pose; }
    Skirmball::FPoint Offset;
    if (From.Tick == To.Tick && MotionTick > Tick)
    {
        // Start at the referee velocity, then brake. Total travel is bounded by two ticks of that velocity.
        const double Lead = MotionTick - Tick;
        const double TravelTicks = Lead <= 1. ? Lead : 2. - FMath::Exp(1. - Lead);
        // Beyond the normal horizon, let the suit settle while waiting for the next observed input.
        if (Lead > BaseCoastTicks)
        {
            Pose.Move = Pose.Move * float(1. - FMath::SmoothStep(BaseCoastTicks, BaseCoastTicks + ExtraGaitTicks, Lead));
        }
        const auto Velocity = From.Velocities[Seat];
        Offset = {float(Velocity.X * TravelTicks / 6000.), float(Velocity.Y * TravelTicks / 6000.)};
    }
    if (Recoveries.IsValidIndex(Seat))
    {
        const auto& Recovery = Recoveries[Seat];
        const double Age = PresentationSeconds - Recovery.StartSeconds;
        if (Recovery.StartSeconds >= 0. && Recovery.Goal == From.LastGoal && Age >= 0. && Age < Recovery.DurationSeconds
            && From.Gestures[Seat].KnockoutTick == Recovery.KnockoutTick)
        {
            Offset = Offset + Recovery.Offset * float(1. - FMath::SmoothStep(0., Recovery.DurationSeconds, Age));
        }
    }
    if (Offset.LengthSquared() > 0.f)
    {
        Pose.Position = Skirmball::FSportCourt::Constrain(Pose.Position + Offset, .49f);
    }
    return Pose;
}

const FChallengerGesture& FMatchView::PlayerGesture(int Seat) const
{
    const auto& Previous = From.Gestures[Seat];
    if ((Previous.Effects & 64) || !To.Gestures.IsValidIndex(Seat)) { return Previous; }
    const auto& Next = To.Gestures[Seat];
    // The following packet dates the fall explicitly. Other actions still belong to their sampled frame.
    if ((Next.Effects & (64 | 128)) == 64 && (From.Pose[Seat] & 4) == (To.Pose[Seat] & 4)
        && Age(Next.KnockoutTick) >= 0.f
        && int16(Next.KnockoutTick - uint16(From.Tick)) > 0) { return Next; }
    return Previous;
}

const FChallengerGesture& FMatchView::HandlingGesture(int Seat) const
{
    const auto& Previous = From.Gestures[Seat];
    if (Ball.State.Carrier != Seat || From.Carrier == Seat || !To.Gestures.IsValidIndex(Seat)) { return Previous; }
    const auto& Next = To.Gestures[Seat];
    if (Next.HasBallContact() && int16(Next.LastThrow - uint16(From.Tick)) > 0 && Age(Next.LastThrow) >= 0.f) { return Next; }
    return Previous;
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
    uint32 Left = Tick < FirstKnown ? From.Tick : uint32(FMath::FloorToDouble(Tick));
    uint32 Right = Tick < FirstKnown ? uint32(FirstKnown) : FMath::Min(Left + 1, To.Tick);
    auto A = At(Left);
    auto B = At(Right);
    if (Tick < FirstKnown)
    {
        for (const auto& Mark : To.BallPhaseSamples)
        {
            if (Mark.Tick <= Left || Mark.Tick >= Right) { continue; }
            if (Mark.Tick <= Tick) { Left = Mark.Tick; A = Mark.Ball; }
            else { Right = Mark.Tick; B = Mark.Ball; break; }
        }
    }
    float FractionalTick = Right > Left ? float((Tick - Left) / (Right - Left)) : 0.f;
    const bool Uncovered = Tick < FirstKnown && Left == From.Tick && Right == uint32(FirstKnown);
    if (Uncovered && A.Carrier >= 0 && !A.bWaiting && !B.bWaiting && B.Carrier < 0 && B.Flight &&
        B.Flight == To.BallFlight && From.LastGoal == To.LastGoal && Right < To.Tick)
    {
        // The referee stamps each launch. Recover the straight airborne segment when the launch sample was lost.
        const uint16 LaunchAge = static_cast<uint16>(static_cast<uint16>(To.Tick) - To.BallLaunchTick);
        const double Launch = double(To.Tick) - LaunchAge;
        if (Launch > From.Tick && Launch <= Tick && FirstKnown - Launch <= FMatchFrame::PreviousBallTicks)
        {
            const auto Next = At(Right + 1);
            if (Next.Carrier < 0 && !Next.bWaiting && Next.Flight == B.Flight && Next.Bearing == B.Bearing)
            {
                A = B;
                B = Next;
                FractionalTick = float(Tick - FirstKnown);
            }
        }
    }
    const bool SamePhase = A.Carrier == B.Carrier && A.bWaiting == B.bWaiting;
    const float Blend = SamePhase ? FractionalTick : 0.f;
    float Power = FMath::Lerp(float(A.Power), float(B.Power), SamePhase && A.Charge == B.Charge ? Blend : 0.f) / 255.f;
    if (Uncovered && SamePhase && A.Carrier >= 0 && !A.bWaiting && !A.Charge && B.Charge &&
        From.LastGoal == To.LastGoal)
    {
        // The meter can grow by at most two rule steps per referee tick. Its first recovered value proves
        // how far back this same windup already existed, even if early releases paused the meter.
        constexpr float StepsToFull = Skirmball::FBall::FullChargeSeconds / Skirmball::FSportMatch::RuleSeconds;
        const int HeldSteps = FMath::RoundToInt(float(B.Power) * StepsToFull / 255.f);
        const double LatestStart = double(Right) - (HeldSteps - 1) / 2;
        if (HeldSteps > 2 && LatestStart > Left && Tick >= LatestStart)
        {
            A.Charge = B.Charge;
            Power = FMath::Max(0.f, (HeldSteps - 2.f * float(Right - Tick)) / StepsToFull);
            A.Power = static_cast<uint8>(FMath::RoundToInt(Power * 255.f));
        }
    }
    // The scoring sample stores the contact on the goal plane. Reach it before the ball disappears.
    const bool ReachesGoal = !A.bWaiting && B.bWaiting && A.Carrier < 0 && B.Carrier < 0 &&
        Right - Left == 1 && Right == To.LastGoal && To.LastScorer >= 0;
    const float Travel = ReachesGoal ? FractionalTick : Blend;
    const float Yaw = A.Rotation * .01f;
    return {A, Position(A.At, B.At, Travel), FMath::Max(0.f, FMath::Lerp(float(A.Height), float(B.Height), Travel)) * .01f,
        Yaw + FMath::FindDeltaAngleDegrees(Yaw, B.Rotation * .01f) * Blend, Power};
}

const FRobotAppearance& FMatchView::NextRobot(int Index) const
{
    const int Next = NextIndex(To.RobotViews, Index, From.RobotViews[Index].Id, NextRobots);
    return Next < 0 ? From.RobotViews[Index] : To.RobotViews[Next];
}

FVector2D FMatchView::RobotPosition(int Index) const
{
    const int Next = NextIndex(To.RobotViews, Index, From.RobotViews[Index].Id, NextRobots);
    const auto Ground = Position(From.Robots[Index], Next >= 0 ? To.Robots[Next] : From.Robots[Index], Fraction);
    if (Next < 0 || MotionTick <= Tick || !FromRobotCoast.IsValidIndex(Index) || !ToRobotCoast.IsValidIndex(Next) ||
        From.RobotViews[Index].Pose != To.RobotViews[Next].Pose || To.RobotViews[Next].RescuePhase ||
        FMath::Abs(int16(To.RobotViews[Next].ActionTick - From.RobotViews[Index].ActionTick)) > 1 ||
        To.bFinished || From.LastGoal != To.LastGoal) { return Ground; }
    const double Progress = FMath::Clamp((MotionTick - Tick) / Skirmball::RemoteRobotMotion::HorizonTicks, 0., 1.);
    const auto Offset = FMath::Lerp(FromRobotCoast[Index], ToRobotCoast[Next], double(Fraction));
    return Ground + Offset * (Progress * (2. - Progress));
}

float FMatchView::RobotDegrees(int Index) const
{
    const int Next = NextIndex(To.RobotViews, Index, From.RobotViews[Index].Id, NextRobots);
    const float A = From.RobotViews[Index].Direction * (360.f / 256.f);
    return Next < 0 ? A : A + FMath::FindDeltaAngleDegrees(A, To.RobotViews[Next].Direction * (360.f / 256.f)) * Fraction;
}

FPresentedProjectile FMatchView::Projectile(int Index) const
{
    const auto& Shot = From.ShotViews[Index];
    const int Next = NextIndex(To.ShotViews, Index, Shot.Id, NextShots);
    const auto End = Next >= 0 ? To.Shots[Next] : From.Shots[Index];
    const float Target = Next >= 0 ? To.ShotViews[Next].Fade : Shot.Fade < 255 ? 0.f : 255.f;
    FPresentedProjectile Sample{Position(From.Shots[Index], End, Fraction), Age(Shot.Born),
                                FMath::Lerp(float(Shot.Fade), Target, Fraction) / 255.f};
    if (Sample.Age < 0.f || MotionTick <= Tick || Next < 0 || From.bFinished || To.bFinished ||
        From.LastGoal != To.LastGoal || !Skirmball::RemoteShotMotion::SameTrajectory(Shot, To.ShotViews[Next]))
    {
        return Sample;
    }
    const auto& Latest = To.ShotViews[Next];
    const bool bGrenade = Shot.Style == 1;
    const bool bFading = Shot.Fade < 255;
    if (Latest.Fade > Shot.Fade || (!bFading && Latest.Fade != 255)) { return Sample; }
    if (bGrenade && (bFading || !Shot.LifeMs || Latest.Landing != Shot.Landing || Latest.LifeMs != Shot.LifeMs)) { return Sample; }

    // First spend the travel between received snapshots before asking for any unconfirmed distance.
    const double Horizon = bGrenade ? BaseCoastTicks : Skirmball::RemoteShotMotion::HorizonTicks;
    const double DrawTick = Tick + FMath::Min(MotionTick - Tick, Horizon);
    const double KnownTick = FMath::Min(DrawTick, double(To.Tick));
    if (To.Tick > From.Tick)
    {
        const float TravelFraction = float((KnownTick - From.Tick) / (To.Tick - From.Tick));
        Sample.Ground = Position(From.Shots[Index], End, TravelFraction);
        Sample.Opacity = FMath::Lerp(float(Shot.Fade), float(Latest.Fade), TravelFraction) / 255.f;
        Sample.Age += float(KnownTick - Tick) / 60.f;
    }
    if (!bGrenade)
    {
        const double ExtraTicks = DrawTick - KnownTick;
        if (ExtraTicks > 0.)
        {
            const auto* Travel = ToShotTravel.IsValidIndex(Next) ? &ToShotTravel[Next] : nullptr;
            if (Travel) { Sample.Ground += Travel->Offset(ExtraTicks); }
            if (bFading)
            {
                Sample.Opacity = Travel && ExtraTicks >= Travel->FadeContactTicks ? 0.f :
                    Skirmball::RemoteShotMotion::RemainingOpacity(Latest.Fade, ExtraTicks);
                Sample.Age += float(ExtraTicks) / 60.f;
            }
        }
        return Sample;
    }

    // A grenade's shadow shares its flight clock. Only the referee removes it or causes a blast.
    const float Remaining = Shot.LifeMs * .001f - Sample.Age;
    if (Remaining > 0.f && DrawTick > KnownTick)
    {
        const float Advance = FMath::Min(Remaining, float(DrawTick - KnownTick) / 60.f);
        Sample.Ground = FMath::Lerp(Sample.Ground, FVector2D(Shot.Landing) * .01, double(Advance / Remaining));
        Sample.Age += Advance;
    }
    return Sample;
}

float FMatchView::Age(uint16 EventTick) const
{
    // Short-lived events may be scheduled in the near future (a throwing wind-up).
    return float(int16(uint16(From.Tick) - EventTick) + (Tick - From.Tick)) / 60.f;
}

void FRemoteMatchHistory::Receive(const FMatchFrame& Frame, double Now)
{
    if (!Entries.Num()) { Entries.SetNum(Capacity); }
    struct FRunnerBeforeGap
    {
        Skirmball::FPoint Drawn;
        float MaximumCorrection;
    };
    TArray<TOptional<FRunnerBeforeGap>, TInlineAllocator<8>> PriorPositions;
    if (Count)
    {
        const auto& Previous = At(Count - 1).Frame;
        const uint32 Newest = Previous.Tick;
        if (Frame.Tick <= Newest) { return; }
        const double Interval = Now - LastReceive;
        const uint32 MissedTicks = Frame.Tick - Newest;
        if (LocomotionTick > Newest && PlayTick >= Newest && Interval <= 1. && MissedTicks <= 60
            && Previous.LastGoal == Frame.LastGoal && Previous.HomeSize == Frame.HomeSize)
        {
            const auto Prior = ViewAt(Previous, PlayTick, LocomotionTick);
            for (int Seat = 0; Seat < Previous.Players.Num(); ++Seat)
            {
                auto& Position = PriorPositions.AddDefaulted_GetRef();
                if (CanCoast(Previous, Seat) && CanCoast(Frame, Seat)
                    && Previous.Gestures[Seat].KnockoutTick == Frame.Gestures[Seat].KnockoutTick)
                {
                    // A long gap can cover more than three metres of ordinary running. Require the two
                    // confirmed positions to be within unboosted running range before extending that bound.
                    const float OrdinaryRange = Skirmball::FChallenger::RunningSpeed * float(MissedTicks) / 60.f;
                    const double ConfirmedDistanceSq = (FVector2D(Frame.Players[Seat]) - FVector2D(Previous.Players[Seat])).SizeSquared() * .0001;
                    const float Limit = ConfirmedDistanceSq <= FMath::Square(OrdinaryRange)
                        ? FMath::Max(MaximumRejoinDistance, OrdinaryRange) : MaximumRejoinDistance;
                    Position = FRunnerBeforeGap{Prior.Player(Seat).Position, Limit};
                }
            }
        }
        if (Interval > .5 || MissedTicks > 30)
        {
            Count = 0;
            First = 0;
        }
        else
        {
            PacketSpacing = FMath::Lerp(PacketSpacing, double(MissedTicks), .06);
            LateMargin = FMath::Max(LateMargin * .98, Interval * 60. - PacketSpacing);
        }
    }
    if (!Count)
    {
        PlayTick = Frame.Tick;
        // A delayed but newer packet can still trail the cosmetic gait already shown before the outage.
        LocomotionTick = FMath::Max(LocomotionTick, PlayTick);
        LastSample = Now;
        ConfirmedRate = 1.;
        RefillRate = 1.;
        // An established viewer keeps playing through a fresh interval. Waiting for the initial
        // buffer a second time freezes a moving suit even after new snapshots arrive.
        Recoveries.Reset();
    }
    if (Count == Capacity) { First = (First + 1) % Capacity; --Count; }
    auto& Entry = Entries[(First + Count++) % Capacity];
    Entry.Frame = Frame;
    Entry.Robots.Reset();
    Entry.Shots.Reset();
    Entry.RobotCoast.SetNumUninitialized(Frame.RobotViews.Num());
    const FEntry* PriorEntry = Count > 1 ? &At(Count - 2) : nullptr;
    for (int I = 0; I < Frame.RobotViews.Num(); ++I)
    {
        const uint32 Id = Frame.RobotViews[I].Id;
        Entry.Robots.Add(Id, I);
        const int* Earlier = PriorEntry ? PriorEntry->Robots.Find(Id) : nullptr;
        Entry.RobotCoast[I] = Earlier ? Skirmball::RemoteRobotMotion::Observe(PriorEntry->Frame, *Earlier, Frame, I) : FVector2D::ZeroVector;
    }
    Entry.ShotTravel.SetNumUninitialized(Frame.ShotViews.Num());
    for (int I = 0; I < Frame.ShotViews.Num(); ++I)
    {
        const uint32 Id = Frame.ShotViews[I].Id;
        Entry.Shots.Add(Id, I);
        const int* Earlier = PriorEntry ? PriorEntry->Shots.Find(Id) : nullptr;
        Entry.ShotTravel[I] = Earlier ? Skirmball::RemoteShotMotion::Observe(PriorEntry->Frame, *Earlier, Frame, I) : Skirmball::RemoteShotMotion::FTravel{};
    }
    if (!PriorPositions.IsEmpty())
    {
        Recoveries.Reset();
        Recoveries.SetNum(Frame.Players.Num());
        const auto Updated = ViewAt(Frame, PlayTick, LocomotionTick);
        for (int Seat = 0; Seat < FMath::Min(PriorPositions.Num(), Frame.Players.Num()); ++Seat)
        {
            if (!PriorPositions[Seat].IsSet() || !CanCoast(Updated.From, Seat) || !CanCoast(Frame, Seat)) { continue; }
            const auto& BeforeGap = PriorPositions[Seat].GetValue();
            const auto Previous = BeforeGap.Drawn;
            const auto Current = Updated.Player(Seat).Position;
            const auto Error = Previous - Current;
            const float Distance = FMath::Sqrt(Error.LengthSquared());
            if (Distance > BeforeGap.MaximumCorrection || Skirmball::FSportCourt::Blocked(Previous, Current, .49f)
                || (Distance > 1.f && Skirmball::FSportCourt::FirstCampEntry(Previous, Current) <= 1.f)) { continue; }
            // Only the drawn runner rejoins. The ball, hits and possession already use the new referee frame.
            const double MaximumDuration = MaximumCorrectionSeconds * FMath::Max(1., double(Distance) / MaximumRejoinDistance);
            const double Duration = FMath::Clamp(double(Distance) / 10., ShortCorrectionSeconds, MaximumDuration);
#if !UE_BUILD_SHIPPING && !UE_SERVER
            if (Distance > MaximumRejoinDistance && FParse::Param(FCommandLine::Get(), TEXT("SkirmballDeliveryTrace")))
            {
                UE_LOG(LogTemp, Display, TEXT("Skirmball runner rejoin seat=%d tick=%u distance=%.3f limit=%.3f duration_ms=%.3f"),
                    Seat, Frame.Tick, Distance, BeforeGap.MaximumCorrection, Duration * 1000.);
            }
#endif
            Recoveries[Seat] = {Error, Now, Duration, Frame.LastGoal, Frame.Gestures[Seat].KnockoutTick};
        }
    }
    LastReceive = Now;
}

double FRemoteMatchHistory::PlayoutReserveTicks() const
{
    const double ExtraReserve = FMath::Min(2., LateMargin * .45);
    return FMath::Clamp(PacketSpacing + LateMargin + .75 + ExtraReserve, 2., 11.);
}

double FRemoteMatchHistory::GaitHorizonTicks() const
{
    // Stretch only the settling gait on a late link. Ball, combat and world travel keep their existing limits.
    const double Budget = BaseCoastTicks + FMath::Clamp((PlayoutReserveTicks() - 5.) * 2., 0., ExtraGaitTicks);
    const double AlreadyShown = Count ? LocomotionTick - At(Count - 1).Frame.Tick : 0.;
    return FMath::Max(Budget, AlreadyShown);
}

FMatchView FRemoteMatchHistory::Sample(const FMatchFrame& AuthorityOrEmpty, double Now)
{
    if (!Count) { return {AuthorityOrEmpty, AuthorityOrEmpty, double(AuthorityOrEmpty.Tick), 0.f}; }
    const double Newest = At(Count - 1).Frame.Tick;
    const double Target = PlayoutReserveTicks();
    const double Delta = FMath::Max(0., Now - LastSample);
    LastSample = Now;
    if (bPlaying)
    {
        const double Remaining = Newest - PlayTick;
        double Rate = FMath::Clamp(1. + (Remaining - Target) * .045, .85, 1.15);
        const double LateAfter = FMath::Max(1.5, PacketSpacing) * 1.25 / 60.;
        if (Now - LastReceive > LateAfter && Remaining > 0.)
        {
            // Ease through the last confirmed poses of an overdue update, including an airborne ball.
            const double Reserve = FMath::Min(5., Target * .75);
            Rate = FMath::Lerp(.25, Rate, FMath::Clamp(Remaining / Reserve, 0., 1.));
        }
        // A refill after a complete hold takes about 1/12 s to regain normal speed.
        // Free-running suit animation has its own clock while the world is out of samples.
        const double FrameTicks = Delta * 60.;
        const double PreviousTick = PlayTick;
        const double RecoveredRate = FMath::Min(Rate, ConfirmedRate + RefillAccelerationPerSecond * Delta);
        PlayTick = FMath::Clamp(PreviousTick + FrameTicks * RecoveredRate, double(At(0).Frame.Tick), Newest);
        if (FrameTicks > 0.) { ConfirmedRate = FMath::Clamp((PlayTick - PreviousTick) / FrameTicks, 0., 1.15); }
        RefillRate = PlayTick < Newest && RecoveredRate < Rate ? ConfirmedRate : 1.;
        if (PlayTick >= Newest)
        {
            LocomotionTick = FMath::Clamp(LocomotionTick + FrameTicks * Rate, PlayTick, Newest + GaitHorizonTicks());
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
        PlayTick = Newest - Target;
        LocomotionTick = FMath::Max(LocomotionTick, PlayTick);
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
    const double Horizon = GaitHorizonTicks();
    const double MotionTick = FMath::Clamp(DrawingTick, Tick, Newest + Horizon);
    int Lower = Count - 1;
    while (Lower > 0 && At(Lower).Frame.Tick > Tick) { --Lower; }
    const auto& A = At(Lower);
    const auto& B = At(FMath::Min(Lower + 1, Count - 1));
    const float Fraction = A.Frame.Tick == B.Frame.Tick ? 0.f : float((Tick - A.Frame.Tick) / (B.Frame.Tick - A.Frame.Tick));
    const double DrawingSeconds = LastSample + FMath::Max(0., MotionTick - LocomotionTick) / 60.;
    FMatchView View{A.Frame, B.Frame, Tick, Fraction, &B.Robots, &B.Shots, MotionTick, Recoveries, Horizon, DrawingSeconds};
    View.FromRobotCoast = A.RobotCoast;
    View.ToRobotCoast = B.RobotCoast;
    View.ToShotTravel = B.ShotTravel;
    View.NewestReceivedTick = At(Count - 1).Frame.Tick;
    View.RefillRate = RefillRate;
    return View;
}

double FMatchView::LastPreparedMotionTick(bool bUseConfirmedSpan) const
{
    const double Available = NewestReceivedTick - Tick;
    // Spend only the history already available to this viewer. This does not delay playback.
    const double Lead = FMath::Max(0., MotionTick - Tick);
    const double ReceivedMotion = Available - FMath::Min(Lead, Available * .4);
    const double Ahead = bUseConfirmedSpan ? FMath::Clamp(ReceivedMotion, 0., 6.) : FMath::Clamp(Available * .5, 0., 4.);
    return FMath::Min(MotionTick + Ahead, NewestReceivedTick + GaitHorizonTicks);
}

FMatchView FRemoteMatchHistory::DrawingAt(const FMatchFrame& AuthorityOrEmpty, const FMatchView& Display, double MotionTick) const
{
    return ViewAt(AuthorityOrEmpty, Display.ConfirmedTickForDrawing(MotionTick), MotionTick);
}

double FMatchView::ConfirmedTickForDrawing(double FutureMotionTick) const
{
    const double Advance = FMath::Max(0., FutureMotionTick - MotionTick);
    // During recovery the gait clock advances by 0.6 ticks per confirmed tick until the lead is gone.
    return Tick + (Advance + FMath::Min(MotionTick - Tick, Advance * (2. / 3.)));
}

double FMatchView::NextDrawingDeadline(double After, double Step, bool bRefineRefill) const
{
    const double Lead = MotionTick - Tick;
    const bool bSubdivide = bRefineRefill && RefillRate < 1. && Step == .5;
    if (NewestReceivedTick <= Tick || (Lead < .00001 && !bSubdivide))
    {
        return (FMath::FloorToDouble(After / Step + .000001) + 1.) * Step;
    }
    const double CurrentTick = FMath::Min(ConfirmedTickForDrawing(After), double(NewestReceivedTick));
    double Boundary = (FMath::FloorToDouble(CurrentTick / Step + .000001) + 1.) * Step;
    if (bSubdivide)
    {
        // Divide the time to the next authored pose into roughly 8.33 ms exposures during acceleration.
        // Several fine subdivisions of a nearly reached boundary would cost CPU without reaching the display.
        constexpr double AccelerationPerTick = RefillAccelerationPerSecond / 60.;
        const double Ahead = FMath::Max(0., CurrentTick - Tick);
        const double Rate = FMath::Sqrt(RefillRate * RefillRate + 2. * AccelerationPerTick * Ahead);
        const double Distance = Boundary - CurrentTick;
        const double EndRate = FMath::Sqrt(Rate * Rate + 2. * AccelerationPerTick * Distance);
        const double TimeToBoundary = 2. * Distance / (Rate + EndRate);
        const int Exposures = FMath::RoundToInt(TimeToBoundary / Step);
        if (Exposures > 1)
        {
            const double Duration = TimeToBoundary / Exposures;
            Boundary = CurrentTick + Duration * (Rate + .5 * AccelerationPerTick * Duration);
        }
    }
    const double Advance = Boundary - Tick;
    return MotionTick + Advance - FMath::Min(Lead, Advance * .4);
}
