#include "ArenaHud.h"
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"

namespace
{
void WriteNetworkDrawing(const FMatchView& Raster, int I, float (&Channels)[32])
{
    const auto& ArtFrame = Raster.From;
    Channels[0] = float(Raster.MotionTick / 60.);
    Raster.Player(I).Write(Channels);
    const auto& Next = Raster.To.Gestures.IsValidIndex(I) ? Raster.To.Gestures[I] : ArtFrame.Gestures[I];
    const bool ReceivedBetweenFrames = Raster.Ball.State.Carrier == I && ArtFrame.Carrier != I;
    const bool KnownGather = ReceivedBetweenFrames && (Next.Effects & 32) && Raster.Age(Next.LastThrow) >= 0.f;
    const auto& Gesture = KnownGather ? Next : ArtFrame.Gestures[I];
    const float Angle = Gesture.Direction * (2.f * PI / 256.f);
    const bool Carrying = Raster.Ball.State.Carrier == I;
    const Skirmball::FChallengerActionPose Action {
        ArtFrame.Equipment[I], I < ArtFrame.HomeSize ? 0 : 1, Gesture.Kind, Carrying, bool(Gesture.Effects & 32),
        bool(Gesture.Effects & 16), bool(Gesture.Effects & 4), bool(Gesture.Effects & 64),
        Gesture.Kind || (Gesture.Effects & 32) ? Raster.Age(Gesture.LastThrow) : 2.f,
        Gesture.Power / 255.f, (Gesture.Effects & 8) ? Raster.Age(Gesture.LastShot) : 3.f,
        float(FMath::Max(Gesture.Shield, Gesture.Reflector)),
        Carrying && Raster.Ball.State.Charge == Skirmball::Shot ? Raster.ChargePower() : -1.f,
        {FMath::Cos(Angle), FMath::Sin(Angle)}, {Gesture.Contact.X * .01f, Gesture.Contact.Y * .01f},
        Gesture.ContactYaw * .0001f};
    Action.Write(Channels);
}
}

bool AArenaHud::PrepareChallengers(const FMatchView& View, FVector2D (&Positions)[8])
{
    const FMatchFrame& Frame = View.From;
    const auto* State = GetWorld()->GetGameState<AMatchState>();
    const bool bNetworkClient = GetNetMode() == NM_Client && State;
    const double Horizon = bNetworkClient ? State->PrepareDrawing(View).MotionTick : View.MotionTick;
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
        const bool Remote = bNetworkClient && !SeatController;
        if (bNetworkClient)
        {
            WriteNetworkDrawing(View, I, Channels);
            Skirmball::FChallengerPose Predicted;
            if (SeatController && SeatController->PredictLocalPose(Predicted, &Channels[0])) { Predicted.Write(Channels); }
        }
        else if (const auto* Mode = GetWorld()->GetAuthGameMode<AArenaGameMode>())
        {
            Skirmball::FChallengerPose Sample;
            float Time = 0.f;
            if (Mode->SampleLocalChallenger(I, Sample, Time)) { Mode->GetMatch().WriteChallengerDrawing(I, Sample, Time, Channels); }
        }
        Positions[I] = FVector2D(Channels[1], Channels[2]);
        const float Time = Channels[0];
        const bool Down = Channels[26] != 0;
        const bool InLocker = (Frame.Pose[I] & 4) != 0;
        const bool Visible = Camera.Shows(Positions[I], InLocker, bHome ? 0 : 1);
        const bool Reset = Remote != Last.Remote || (Remote ? View.MotionTick < Last.DisplayTick : Time < Last.Time);
        if (Reset || Down != Last.Down) { Last.FellAt = Time; }
        const bool Settled = Down && Time - Last.FellAt > .5f;
        const bool Shopping = InLocker && Channels[3]*Channels[3]+Channels[4]*Channels[4] < .001f && Channels[9] == Last.Capacity;
        if (Remote && Drawing)
        {
            const bool Restart = Reset || (Visible && !Last.bVisible);
            const double Step = Visible ? (Shopping ? 2. : .5) : 4.;
            const double End = Visible && !Shopping && !Settled ? Horizon : View.MotionTick;
            double Cursor = Restart ? -1. : Last.ScheduledTick;
            double Next = View.MotionTick;
            // Keep the 120 Hz authored poses aligned to 60 Hz ownership and gesture boundaries.
            // When the gait has coasted ahead, convert those boundaries to its recovering clock.
            const double Lead = View.MotionTick - View.Tick;
            auto NextDeadline = [&](double After)
            {
                if (Lead < .00001 || Horizon <= View.MotionTick)
                {
                    return (FMath::FloorToDouble(After / Step + .000001) + 1.) * Step;
                }
                const auto Current = State->DrawingAt(View, After);
                const double Boundary = (FMath::FloorToDouble(Current.Tick / Step + .000001) + 1.) * Step;
                const double Delta = Boundary - View.Tick;
                return View.MotionTick + Delta - FMath::Min(Lead, Delta * .4);
            };
            if (Cursor >= 0. && Cursor >= View.MotionTick - Step) { Next = FMath::Max(View.MotionTick, NextDeadline(Cursor)); }
            float Batch[18][32] {};
            int Count = 0;
            while ((!Settled || !Last.Ready || Restart) && Next <= End && Count < UE_ARRAY_COUNT(Batch))
            {
                WriteNetworkDrawing(State->DrawingAt(View, Next), I, Batch[Count++]);
                Cursor = Next;
                Next = NextDeadline(Cursor);
                if (Next <= Cursor + .000001) { break; }
            }
            if (Drawing->QueueRemote(I, &Batch[0][0], Count, float(View.MotionTick / 60.), Visible, Restart))
            {
                if (Count) { Last.ScheduledTick = Cursor; Last.Time = Batch[Count-1][0]; }
                if (!Last.Ready) { Last.Ready = Drawing->Present(I, *RigTextures[I], BallSockets[I], float(View.MotionTick / 60.)); }
            }
            Last.DisplayTick = View.MotionTick;
        }
        else
        {
            const float Interval = Visible ? (Shopping ? 1.f/30.f : 0.f) : 1.f/15.f;
            if (Drawing && (!Last.Ready || Reset || (!Settled && Time != Last.Time && Time - Last.Time >= Interval)))
            {
                if (Drawing->Queue(I, Channels, Visible) && !Last.Ready) { Last.Ready = Drawing->Present(I, *RigTextures[I], BallSockets[I]); }
                Last.Time = Time;
            }
        }
        Last.Down = Down;
        Last.Remote = Remote;
        Last.bVisible = Visible;
        Last.Capacity = static_cast<int>(Channels[9]);
        Ready &= Last.Ready;
    }
    return Ready;
}
