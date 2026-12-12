#include "ArenaHud.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Engine/World.h"
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Misc/CommandLine.h"

namespace
{
Skirmball::FChallengerPose WriteNetworkDrawing(const FMatchView& Raster, int I, float (&Channels)[32])
{
    const auto& ArtFrame = Raster.From;
    Channels[0] = float(Raster.MotionTick / 60.);
    const auto Pose = Raster.Player(I);
    Pose.Write(Channels);
    const auto& Gesture = ArtFrame.Gestures[I];
    const auto& Handling = Raster.HandlingGesture(I);
    const auto& Fall = Raster.PlayerGesture(I);
    const float Angle = Handling.Direction * (2.f * PI / 256.f);
    const bool Carrying = Raster.Ball.State.Carrier == I;
    const Skirmball::FChallengerActionPose Action {
        ArtFrame.Equipment[I], I < ArtFrame.HomeSize ? 0 : 1, Handling.Kind, Carrying, Handling.IsGroundPickup(),
        bool(Gesture.Effects & 4), Gesture.HealMount / 255.f,
        (Gesture.Effects & 128 ? -1.f : 1.f) * (1.f + float(Gesture.HealDose) / Skirmball::FPersonalCapacity::HealCapacity),
        Fall.Effects & 64 ? FMath::Max(0.f, Raster.Age(Fall.KnockoutTick)) + .001f : 0.f,
        Handling.Kind || Handling.HasBallContact() ? Raster.Age(Handling.LastThrow) : 2.f,
        Handling.Power / 255.f, (Gesture.Effects & 8) ? Raster.Age(Gesture.LastShot) : 3.f,
        Gesture.FieldReserve / 255.f,
        Carrying && Raster.Ball.State.Charge == Skirmball::Shot ? Raster.ChargePower() : -1.f,
        {FMath::Cos(Angle), FMath::Sin(Angle)}, {Handling.Contact.X * .01f, Handling.Contact.Y * .01f},
        Handling.ContactYaw * .0001f};
    Action.Write(Channels);
    return Pose;
}
}

bool AArenaHud::PrepareChallengers(const FMatchView& View, FVector2D (&Positions)[8], uint8& DashMask)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_PrepareChallengers);
    const FMatchFrame& Frame = View.From;
    const auto* State = GetWorld()->GetGameState<AMatchState>();
    const bool bNetworkClient = GetNetMode() == NM_Client && State;
#if UE_BUILD_SHIPPING
    constexpr bool bUseConfirmedSpan = true;
    constexpr bool bRefineRefill = true;
#else
    static const bool bUseConfirmedSpan = !FParse::Param(FCommandLine::Get(), TEXT("SkirmballUseHalfPoseReserve"));
    static const bool bRefineRefill = !FParse::Param(FCommandLine::Get(), TEXT("SkirmballUniformPoseIntervals"));
#endif
    const double Horizon = bNetworkClient ? View.LastPreparedMotionTick(bUseConfirmedSpan) : View.MotionTick;
    // Seats often request the same half-tick. Interpolate the common ball and world state once per viewport.
    struct FPreparedSample { double Deadline; FMatchView Sample; };
    TArray<FPreparedSample, TInlineAllocator<18>> Prepared;
    auto DrawingAt = [&](double Deadline) -> const FMatchView&
    {
        if (Deadline == View.MotionTick) { return View; }
        for (const auto& Entry : Prepared)
        {
            if (Entry.Deadline == Deadline) { return Entry.Sample; }
        }
        return Prepared.Add_GetRef({Deadline, State->DrawingAt(View, Deadline)}).Sample;
    };
    bool Ready = Drawing && !Frame.Players.IsEmpty() && Frame.Players.Num() <= 8;
    for (int I = 0; I < FMath::Min(Frame.Players.Num(), 8); ++I)
    {
        const bool bHome = I < Frame.HomeSize;
        while (RigTextures.Num() <= I)
        {
            auto* Texture = UTexture2D::CreateTransient(FChallengerDrawing::Side, FChallengerDrawing::Side, PF_R8G8B8A8);
            Texture->NeverStream = true;
            Texture->UpdateResource();
            RigTextures.Add(Texture);
        }
        const AMatchController* SeatController = nullptr;
        if (bNetworkClient && GetGameInstance())
        {
            for (const ULocalPlayer* Local : GetGameInstance()->GetLocalPlayers())
            {
                const auto* Controller = Cast<AMatchController>(Local->PlayerController);
                if (Controller && Controller->GetSeat() == I) { SeatController = Controller; break; }
            }
        }

        auto& Last = Painted[I];
        float Channels[32] {};
        Last.JumpHeight = 0.f;
        const bool Remote = bNetworkClient && !SeatController;
        bool Dashing = (Frame.Pose[I] & 1) != 0;
        if (bNetworkClient)
        {
            auto Pose = WriteNetworkDrawing(View, I, Channels);
            if (SeatController && SeatController->PredictLocalPose(Pose, &Channels[0])) { Pose.Write(Channels); }
            Last.DashHeading = {Pose.DashDirection.X, -Pose.DashDirection.Y};
            Last.DashTravel = Pose.Dashing ? Pose.DashTravel : 0.f;
            Last.JumpHeight = Pose.JumpHeight;
            Dashing = Pose.Dashing;
        }
        else if (const auto* Mode = GetWorld()->GetAuthGameMode<AArenaGameMode>())
        {
            Skirmball::FChallengerPose Sample;
            float Time = 0.f;
            if (Mode->SampleLocalChallenger(I, Sample, Time))
            {
                Mode->GetMatch().WriteChallengerDrawing(I, Sample, Time, Channels);
                Last.JumpHeight = Sample.JumpHeight;
            }
        }
        if (Dashing) { DashMask |= 1u << I; }
        Positions[I] = FVector2D(Channels[1], Channels[2]);
        const float Time = Channels[0];
        const bool Down = Channels[26] != 0;
        const bool InLocker = (Frame.Pose[I] & 4) != 0;
        const bool Visible = Camera.Shows(Positions[I], InLocker, bHome ? 0 : 1);
        const bool Reset = Remote != Last.Remote || (Remote ? View.MotionTick < Last.DisplayTick : Time < Last.Time);
        const bool Carried = Channels[13] < 0.f;
        const bool DeliveryScan = Carried && Frame.RobotViews.ContainsByPredicate([I](const FRobotAppearance& Robot) {
            return Robot.Passenger == I && Robot.IsScanning() && Robot.RescuePhase == uint8(Skirmball::ERescuePhase::Delivery);
        });
        const bool ChangedPatient = Down != Last.Down || Carried != Last.Carried;
        const bool ChangedScan = DeliveryScan != Last.DeliveryScan;
        if (Reset || ChangedPatient) { Last.FellAt = Time; }
        Last.Down = Down;
        Last.Carried = Carried;
        Last.DeliveryScan = DeliveryScan;
        // The stretcher can keep the settled texture only after the actual fall has reached the screen.
        Last.Settled = Down && !DeliveryScan && Time - Last.FellAt > .5f && Last.Ready && Drawing
            && Drawing->PaintedSeconds(I) >= Last.FellAt + .39f;
        const bool Settled = Last.Settled;
        const bool Shopping = InLocker && Channels[3]*Channels[3]+Channels[4]*Channels[4] < .001f && Channels[9] == Last.Capacity;
        if (Remote && Drawing)
        {
            // A dated fall or release can already be painted in the confirmed reserve.
            // Keep it for its due frame. Rebuild when new evidence changes the queued action.
            const bool Restart = Reset || ChangedScan || (Visible && !Last.bVisible) ||
                Last.ScheduledPhases.NeedsCorrection(Channels);
            const double Step = Visible ? (Shopping ? 2. : .5) : 4.;
            const double End = Visible && !Shopping && !Settled ? Horizon : View.MotionTick;
            double Cursor = Restart ? -1. : Last.ScheduledTick;
            double Next = View.MotionTick;
            // Keep the 120 Hz authored poses aligned to 60 Hz ownership and gesture boundaries.
            // When the gait has coasted ahead, convert those boundaries to its recovering clock.
            auto NextDeadline = [&](double After) { return View.NextDrawingDeadline(After, Step, bRefineRefill); };
            if (Cursor >= 0. && Cursor >= View.MotionTick - Step) { Next = FMath::Max(View.MotionTick, NextDeadline(Cursor)); }
            float Batch[18][32] {};
            int Count = 0;
            while ((!Settled || !Last.Ready || Restart) && Next <= End && Count < UE_ARRAY_COUNT(Batch))
            {
                WriteNetworkDrawing(DrawingAt(Next), I, Batch[Count++]);
                Cursor = Next;
                Next = NextDeadline(Cursor);
                if (Next <= Cursor + .000001) { break; }
            }
            if (Drawing->QueueRemote(I, &Batch[0][0], Count, float(View.MotionTick / 60.), Visible, Restart))
            {
#if !UE_BUILD_SHIPPING && !UE_SERVER
                if (auto* Trace = Probe.Receiving()) { Trace->Schedule(I, &Batch[0][0], Count, Restart); }
#endif
                if (Restart) { Last.ScheduledPhases.Reset(); }
                for (int Sample = 0; Sample < Count; ++Sample) { Last.ScheduledPhases.Record(Batch[Sample]); }
                if (Count) { Last.ScheduledTick = Cursor; Last.Time = Batch[Count-1][0]; }
                if (!Last.Ready) { Last.Ready = Drawing->Present(I, *RigTextures[I], PoseSockets[I], float(View.MotionTick / 60.)); }
            }
            Last.DisplayTick = View.MotionTick;
        }
        else
        {
            const float Interval = Visible ? (Shopping ? 1.f/30.f : 0.f) : 1.f/15.f;
            if (Drawing && (!Last.Ready || Reset || (!Settled && Time != Last.Time && Time - Last.Time >= Interval)))
            {
                if (Drawing->Queue(I, Channels, Visible) && !Last.Ready) { Last.Ready = Drawing->Present(I, *RigTextures[I], PoseSockets[I]); }
                Last.Time = Time;
            }
        }
        Last.Remote = Remote;
        Last.bVisible = Visible;
        Last.Capacity = static_cast<int>(Channels[9]);
        Ready &= Last.Ready;
    }
    return Ready;
}
