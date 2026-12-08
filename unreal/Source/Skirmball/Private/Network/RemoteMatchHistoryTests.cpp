#if WITH_DEV_AUTOMATION_TESTS

#include "RemoteMatchHistory.h"
#include "MatchController.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballRemoteMatchTest, "Skirmball.Network.Presentation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballRemoteMatchTest::RunTest(const FString&)
{
    FOwnerCommandHistory Input;
    FSeatSample Command;
    for (uint32 Sequence = 1; Sequence <= 80; ++Sequence)
    {
        Command.Sequence = Sequence;
        const auto& Packet = Input.Record(Command, 0);
        TestTrue(TEXT("Retransmits at most sixteen commands"), Packet.Num() <= 16);
        TestEqual(TEXT("Newest input always goes on the wire"), Packet.Last().Sequence, Sequence);
        if (Sequence == 24)
        {
            TestEqual(TEXT("A delayed correction can replay all twenty-four pending inputs"), Input.ForPrediction().Num(), 24);
            TestEqual(TEXT("Datagram preserves the latest sixteen inputs"), Packet[0].Sequence, 9u);
        }
    }
    TestEqual(TEXT("Prediction retains a bounded window after an outage"), Input.ForPrediction().Num(), 64);
    Command.Sequence = 81;
    Input.Record(Command, 75);
    TestEqual(TEXT("Applied inputs stop replaying on acknowledgement"), Input.ForPrediction()[0].Sequence, 76u);
    for (bool bFinished : {false, true})
    {
        FMatchFrame Sent, Received;
        Sent.Home = bFinished ? 3 : 300;
        Sent.Away = bFinished ? 2 : 257;
        Sent.bFinished = bFinished;
        TArray<uint8> Bytes;
        FMemoryWriter Writer(Bytes);
        bool bOk = false;
        Sent.NetSerialize(Writer, nullptr, bOk);
        TestTrue(TEXT("Writes regulation and long-running practice scores"), bOk);
        FMemoryReader Reader(Bytes);
        Received.NetSerialize(Reader, nullptr, bOk);
        TestTrue(TEXT("Reads the complete score frame"), bOk);
        TestEqual(TEXT("Home score survives transport"), Received.Home, Sent.Home);
        TestEqual(TEXT("Away score survives transport"), Received.Away, Sent.Away);
        TestEqual(TEXT("Match completion is decided by the referee"), Received.bFinished, bFinished);
    }
    FMatchFrame A, B;
    A.Tick = 65535;
    B.Tick = 65537;
    A.Ball = {100, 0}; B.Ball = {300, 0};
    A.BallRotation = 17900; B.BallRotation = -17900;
    A.Shots = {{100, 0}, {400, 0}}; B.Shots = {{600, 0}, {900, 0}};
    A.ShotViews.SetNum(2); B.ShotViews.SetNum(2);
    A.ShotViews[0].Id = 4; A.ShotViews[1].Id = 7;
    B.ShotViews[0].Id = 7; B.ShotViews[1].Id = 13;
    TMap<uint32, int32> Lookup;
    Lookup.Add(7, 0); Lookup.Add(13, 1);
    FMatchView Half{A, B, 65536., .5f, nullptr, &Lookup};
    TestEqual(TEXT("Ball advances inside the tick interval"), Half.BallPosition().X, 2.);
    TestEqual(TEXT("Ball turns across the angle seam"), Half.BallDegrees(), 180.f);
    TestEqual(TEXT("Removed shot holds its own position"), Half.ShotPosition(0).X, 1.);
    TestEqual(TEXT("Surviving shot follows its ID after compaction"), Half.ShotPosition(1).X, 5.);
    TestTrue(TEXT("Future release remains in the wind-up across the tick wrap"), Half.Age(2) < 0.f);
    A.Robots = {{100, 0}, {400, 0}}; B.Robots = {{800, 0}, {900, 0}};
    A.RobotViews.SetNum(2); B.RobotViews.SetNum(2);
    A.RobotViews[0].Id = 4; A.RobotViews[1].Id = 7; A.RobotViews[1].Direction = 254;
    B.RobotViews[0].Id = 7; B.RobotViews[1].Id = 13; B.RobotViews[0].Direction = 2;
    const FMatchView Fleet{A, B, 65536., .5f, &Lookup, &Lookup};
    TestEqual(TEXT("Departing robot holds until its disappearance"), Fleet.RobotPosition(0).X, 1.);
    TestEqual(TEXT("Surviving robot follows its ID"), Fleet.RobotPosition(1).X, 6.);
    TestEqual(TEXT("Turning robot crosses the heading seam by the short arc"), Fleet.RobotDegrees(1), 360.f);
    B.Carrier = 0;
    TestEqual(TEXT("Possession changes only at the authoritative boundary"), (FMatchView{A, B, 65536., .5f}).BallPosition().X, 1.);
    B.BallHistory.Add(B.CurrentBall());
    B.BallHistory[0].At = {210,0};
    const FMatchView Reception{A, B, 65536.5, .75f};
    TestEqual(TEXT("A missed reception is displayed at its real tick"), int(Reception.Ball.State.Carrier), 0);
    TestEqual(TEXT("Received ball motion resumes between the recovered ticks"), Reception.BallPosition().X, 2.55, .00001);

    FRemoteMatchHistory History;
    FMatchFrame Frame;
    double Previous = 0;
    int Intermediate = 0;
    for (int I = 0; I <= 300; ++I)
    {
        const double Now = I / 180.;
        if (I % 3 == 0 && (I < 120 || I >= 129))
        {
            Frame.Tick = I / 3 + 1;
            History.Receive(Frame, Now);
            auto Stale = Frame;
            --Stale.Tick;
            History.Receive(Stale, Now);
        }
        const auto Sample = History.Sample(Frame, Now);
        TestTrue(TEXT("Presentation time never goes backwards"), Sample.Tick >= Previous);
        TestTrue(TEXT("Presentation time stays between received states"), Sample.Tick >= Sample.From.Tick && Sample.Tick <= Sample.To.Tick);
        const auto Prepared = History.PrepareDrawing(Frame, Sample);
        TestTrue(TEXT("Raster preparation stays within received future states"), Prepared.Tick >= Sample.Tick && Prepared.Tick <= Frame.Tick);
        TestEqual(TEXT("Preparing the next drawing does not advance presentation"), History.Sample(Frame, Now).Tick, Sample.Tick);
        Previous = Sample.Tick;
        if (Sample.Fraction > 0.f && Sample.Fraction < 1.f) { ++Intermediate; }
    }
    TestTrue(TEXT("Renders intermediate poses at display cadence"), Intermediate > 180);
    FRemoteMatchHistory Gap;
    FMatchFrame Runner;
    Runner.Players = {{-1000, -1000}};
    Runner.Velocities = {{600, 0}};
    Runner.Gestures.SetNum(1);
    Runner.Pose = {2};
    Runner.Heading = {0};
    Runner.Ball = {-1200, -1000};
    for (int I = 0; I <= 30; ++I)
    {
        Runner.Tick = 100 + I;
        Runner.Players[0].X = -1000 + I * 10;
        Gap.Receive(Runner, I / 60.);
        Gap.Sample(Runner, I / 60.);
    }
    const auto Frontier = Gap.Sample(Runner, .5 + .025);
    const auto PreparedFrontier = Gap.PrepareDrawing(Runner, Frontier);
    TestTrue(TEXT("Available poses remain distinct when the last confirmed interval runs low"),
        Frontier.MotionTick >= Runner.Tick || (PreparedFrontier.MotionTick >= Frontier.MotionTick && PreparedFrontier.MotionTick < Runner.Tick));
    for (int I = 1; I <= 32; ++I) { Gap.Sample(Runner, .525 + I / 144.); }
    const double BeforeArrival = .751;
    const auto Late = Gap.Sample(Runner, BeforeArrival);
    const auto Shown = Late.Player(0).Position;
    TestEqual(TEXT("251 ms gap holds the confirmed ball tick"), Late.Tick, 130.);
    TestEqual(TEXT("Unconfirmed movement cannot change the free ball"), Late.BallPosition().X, -12.);
    TestEqual(TEXT("The locomotion clock has a finite horizon"), Late.MotionTick, 136.);
    TestTrue(TEXT("A moving Challenger coasts by at most two velocity ticks"), Shown.X > -7.f && Shown.X <= -6.8f);
    Runner.Tick += 15;
    Runner.Players[0].X -= 150;
    Runner.Velocities[0].X = -600;
    Gap.Receive(Runner, BeforeArrival);
    const auto Rejoined = Gap.Sample(Runner, BeforeArrival);
    TestEqual(TEXT("Reception at the same instant cannot jump the ball or event clock"), Rejoined.Tick, Late.Tick);
    TestEqual(TEXT("Reversal received after a gap preserves the drawn ground position"), Rejoined.Player(0).Position.X, Shown.X, .001f);
    const auto Future = Gap.PrepareDrawing(Runner, Rejoined);
    TestTrue(TEXT("A packet burst can prepare several distinct poses using existing history"), Future.MotionTick >= Rejoined.MotionTick + 3.);
    for (double Delta = .25; Delta <= 3.; Delta += .25)
    {
        const auto Pose = Gap.DrawingAt(Runner, Rejoined, Rejoined.MotionTick + Delta);
        TestEqual(TEXT("A prepared gait retains its exact display deadline"), Pose.MotionTick, Rejoined.MotionTick + Delta);
        TestEqual(TEXT("Events and hands use the recovering confirmed clock"), Pose.Tick, Rejoined.Tick + Delta / .6, .00001);
    }
    const auto Settled = Gap.Sample(Runner, BeforeArrival + .09);
    TestTrue(TEXT("A confirmed reversal takes effect after the correction window"), Settled.Player(0).Position.X < -7.5f);
    Runner.Carrier = 0;
    Runner.Tick += 2;
    Gap.Receive(Runner, .86);
    const auto Carrying = Gap.Sample(Runner, 1.15);
    TestEqual(TEXT("The carrier stays at its confirmed ground position"), Carrying.Player(0).Position.X, Runner.Players[0].X * .01f, .001f);
    Frame.Tick += 120;
    History.Receive(Frame, 4.);
    const auto Recovered = History.Sample(Frame, 4.);
    TestEqual(TEXT("Recovery starts a fresh interval after an outage"), Recovered.Tick, double(Frame.Tick));
    return true;
}
#endif
