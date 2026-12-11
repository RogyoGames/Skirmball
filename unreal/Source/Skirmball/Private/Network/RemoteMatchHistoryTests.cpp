#if WITH_DEV_AUTOMATION_TESTS

#include "RemoteMatchHistory.h"
#include "RemoteRobotMotion.h"
#include "RemoteShotMotion.h"
#include "MatchController.h"
#include "../Match/SportMatch.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballCentreJumpNetTest, "Skirmball.Network.CentreJump",
                                 EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballCentreJumpNetTest::RunTest(const FString&)
{
    FOwnerMovement Sent, Received;
    Skirmball::FChallenger Body;
    Body.Position = {1.f, 4.95f};
    Body.CentreJump = {-663, 25};
    for (uint32 Tick : {300u, 301u})
    {
        Sent.Capture(Tick, 40, Body, false, false);
        FBitWriter Wire(0, true);
        bool Complete = false;
        Sent.NetSerialize(Wire, nullptr, Complete);
        if (!TestTrue(TEXT("Owner correction encodes on its own stream"), Complete))
        {
            return false;
        }
        FBitReader Incoming(Wire.GetData(), Wire.GetNumBits());
        Received.NetSerialize(Incoming, nullptr, Complete);
        if (!TestTrue(TEXT("Owner correction decodes completely"), Complete && Incoming.GetBitsLeft() == 0))
        {
            return false;
        }
        Skirmball::FChallenger Replay;
        Received.Restore(Replay);
        TestEqual(TEXT("Owner restores or clears the remaining duration"), Replay.CentreJump.StepsLeft,
                  Body.CentreJump.StepsLeft);
        TestEqual(TEXT("Owner restores or clears the exit lane coordinate"), Replay.CentreJump.ExitCentimetres,
                  Body.CentreJump.ExitCentimetres);
        Body.CentreJump = {};
    }

    FMatchFrame Before, Flying, Landed;
    Before.Tick = 290;
    Before.Players = {{1040, 495}};
    Before.Heading = {0};
    Before.Pose = {0};
    Before.Velocities = {{-610, 0}};
    Before.Gestures.SetNum(1);
    Flying = Before;
    Flying.Tick = 306;
    Flying.Players[0] = {-40, 495};
    Flying.Gestures[0].CentreJumpSteps = 24;
    Landed = Before;
    Landed.Tick = 324;
    Landed.Players[0] = {-663, 495};
    FMatchView Ahead{Before, Flying, 291., .0625f};
    TestEqual(TEXT("A future confirmed jump has no early lift"), Ahead.Player(0).JumpHeight, 0.f);
    FMatchView Recovered{Before, Flying, 305., .9375f};
    TestTrue(TEXT("The first received active frame can restore the flight phase"),
             Recovered.Player(0).JumpHeight > 1.4f);
    FMatchView Stale{Flying, Flying, 306., 0.f};
    Stale.MotionTick = 317.;
    const auto HeldPose = Stale.Player(0);
    TestEqual(TEXT("A missing observer update holds confirmed lift"), HeldPose.JumpHeight, 1.5f);
    TestEqual(TEXT("A missing observer update holds the last confirmed air position"), HeldPose.Position.X, -.4f,
              .00001f);
    FMatchView Expired{Flying, Landed, 322., 16.f / 18.f};
    TestEqual(TEXT("An older airborne frame cannot lift a landed player"), Expired.Player(0).JumpHeight, 0.f);
    FMatchView Missed{Before, Landed, 310., 20.f / 34.f};
    TestEqual(TEXT("A fully missed jump does not replay at recovery"), Missed.Player(0).JumpHeight, 0.f);
    return true;
}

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
    enum class EResultCase { Practice, GoldenGoal, GoalLimit, FullTime };
    for (auto ResultCase : {EResultCase::Practice, EResultCase::GoldenGoal, EResultCase::GoalLimit, EResultCase::FullTime})
    {
        const bool bFinished = ResultCase != EResultCase::Practice;
        FMatchFrame Sent, Received;
        Sent.Home = bFinished ? 3 : 300;
        Sent.Away = bFinished ? 2 : 257;
        Sent.bFinished = bFinished;
        Sent.SecondsLeft = bFinished ? 0 : 299;
        Sent.bPractice = !bFinished;
        Sent.bGoldenGoal = ResultCase == EResultCase::GoldenGoal;
        Sent.bWonByGoalLimit = ResultCase == EResultCase::GoalLimit;
        Sent.FinishedAtTick = bFinished ? 19564 : 0;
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
        TestEqual(TEXT("Regulation clock survives transport"), Received.SecondsLeft, Sent.SecondsLeft);
        TestEqual(TEXT("Golden goal survives transport"), Received.bGoldenGoal, Sent.bGoldenGoal);
        TestEqual(TEXT("A goal-limit win below the default target survives transport"), Received.bWonByGoalLimit, Sent.bWonByGoalLimit);
        TestEqual(TEXT("Practice mode survives transport"), Received.bPractice, Sent.bPractice);
        TestEqual(TEXT("Celebration starts on the referee tick"), Received.FinishedAtTick, Sent.FinishedAtTick);
    }
    FMatchFrame Result;
    Result.FinishedAtTick = 65'530;
    Result.Tick = Result.FinishedAtTick + 180;
    TestFalse(TEXT("Live matches have no result panel"), Result.ShowsResultAt(Result.Tick));
    Result.bFinished = true;
    TestFalse(TEXT("A newer receipt cannot cover the final celebration early"), Result.ShowsResultAt(Result.FinishedAtTick + 167.99));
    TestTrue(TEXT("The result opens 2.8 presented seconds after full time"), Result.ShowsResultAt(Result.FinishedAtTick + 168.));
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

    for (const int Side : {-1, 1})
    {
        FMatchFrame Flying, Scored;
        Flying.Tick = 65'534;
        Flying.Ball = {Side * 3133, -126};
        Flying.BallFlight = 4;
        Scored = Flying;
        Scored.Tick += 4;
        Scored.LastGoal = Flying.Tick + 1;
        Scored.LastScorer = Side > 0 ? 0 : 1;
        Scored.Ball = {Side * 3237, -118};
        Scored.BallFlight = 0;
        Scored.bWaitingForKickoff = true;
        Scored.BallHistory.Init(Scored.CurrentBall(), 3);
        const double BeforeImpact = Flying.Tick + .75;
        const FMatchView Shot{Flying, Scored, BeforeImpact, .1875f};
        TestEqual(TEXT("An airborne shot approaches the confirmed net impact between packets"),
            Shot.BallPosition().X, Side * 32.11, .0001);
        TestTrue(TEXT("The shot remains visible until the referee scores"), !Shot.Ball.State.bWaiting && Shot.Ball.State.Flight == 4);
        const FMatchView Net{Flying, Scored, double(Scored.LastGoal), .25f};
        TestTrue(TEXT("The goal hides the ball on its stamped tick"), Net.Ball.State.bWaiting);
        Scored.LastGoal = Flying.Tick - 20;
        Scored.BallHistory[0].At = FIntPoint::ZeroValue;
        const FMatchView Restart{Flying, Scored, BeforeImpact, .1875f};
        TestEqual(TEXT("A collection or restart never sweeps the ball to the centre"), Restart.BallPosition().X, Side * 31.33, .0001);
    }

    FMatchFrame Launch;
    Launch.Tick = 65'540;
    Launch.Shots = {{100, 0}};
    auto& Grenade = Launch.ShotViews.AddDefaulted_GetRef();
    Grenade.Id = 14; Grenade.Style = 1; Grenade.Born = uint16(Launch.Tick - 12);
    Grenade.Landing = {500, 0}; Grenade.LifeMs = 600;
    FMatchView Interrupted{Launch, Launch, double(Launch.Tick), 0.f};
    Interrupted.MotionTick = Launch.Tick + 10.;
    const auto Airborne = Interrupted.Projectile(0);
    TestTrue(TEXT("A starved grenade uses at most six ticks of its confirmed trajectory"),
        Airborne.Ground.Equals({2., 0.}, .002) && FMath::IsNearlyEqual(Airborne.Age, .3f));
    TestEqual(TEXT("The impact clock still uses the referee tick"), Interrupted.Age(Grenade.Born), .2f);
    FMatchFrame Later = Launch;
    Later.Tick += 4;
    Later.Shots[0] = {160, 0};
    FMatchView Receiving{Launch, Later, double(Launch.Tick), 0.f};
    Receiving.MotionTick += 2.;
    TestTrue(TEXT("Returning samples take precedence over a projection"),
        Receiving.Projectile(0).Ground.Equals({1.3, 0.}, .001));
    Later.ShotViews[0].Fade = 200;
    TestTrue(TEXT("A confirmed stop suppresses leading the impact"), Receiving.Projectile(0).Ground.Equals({1., 0.}));
    Grenade.LifeMs = 220;
    TestTrue(TEXT("An overdue grenade stays at the confirmed landing"), Interrupted.Projectile(0).Ground.Equals({5., 0.}, .001));
    TestTrue(TEXT("Future release remains in the wind-up across the tick wrap"), Half.Age(2) < 0.f);

    FMatchFrame BeforeRound, FlyingRound;
    BeforeRound.Tick = 65'534;
    BeforeRound.ShotViews.SetNum(1);
    auto& Round = BeforeRound.ShotViews[0];
    Round.Id = 36; Round.Style = 4; Round.Team = -1; Round.Born = uint16(BeforeRound.Tick - 10);
    BeforeRound.Shots.Add({0, 0});
    FlyingRound = BeforeRound;
    FlyingRound.Tick += 4;
    FlyingRound.Shots[0] = {22, 0};
    const auto Step = Skirmball::RemoteShotMotion::Observe(BeforeRound, 0, FlyingRound, 0);
    TestTrue(TEXT("A fleet round preserves observed speed across the tick wrap"), Step.MetresPerTick.Equals({.055, 0.}, .00001));
    TArray<Skirmball::RemoteShotMotion::FTravel> Travel{Step};
    FMatchView InterruptedRound{FlyingRound, FlyingRound, double(FlyingRound.Tick), 0.f};
    InterruptedRound.ToShotTravel = Travel;
    InterruptedRound.MotionTick += 12.;
    TestTrue(TEXT("A fleet round spends at most six unconfirmed ticks in the open court"),
        InterruptedRound.ShotPosition(0).Equals({.55, 0.}, .00001));
    FMatchView RecoveringRound{BeforeRound, FlyingRound, double(BeforeRound.Tick), 0.f};
    RecoveringRound.MotionTick += 2.;
    TestTrue(TEXT("The visible shot follows confirmed travel first"), RecoveringRound.ShotPosition(0).Equals({.11, 0.}, .00001));
    FlyingRound.Players.Add({150, 100});
    const auto Approaching = Skirmball::RemoteShotMotion::Observe(BeforeRound, 0, FlyingRound, 0);
    TestTrue(TEXT("A nearby runner shortens the safe flight to a fraction of a tick"),
        Approaching.SafeTicks > 0. && Approaching.SafeTicks < 1.);
    FlyingRound.Players[0] = {23, 0};
    TestEqual(TEXT("A potential contact at the confirmed centre blocks all extra movement"),
        Skirmball::RemoteShotMotion::Observe(BeforeRound, 0, FlyingRound, 0).SafeTicks, 0.);
    FlyingRound.Players.Reset();
    FlyingRound.ShotViews[0].Team = 0;
    TestTrue(TEXT("A reflected shot cannot continue a prior trajectory"),
        Skirmball::RemoteShotMotion::Observe(BeforeRound, 0, FlyingRound, 0).SafeTicks == 0.);
    TestTrue(TEXT("Reflections retain the event clock"), RecoveringRound.ShotPosition(0).IsZero());
    FlyingRound.ShotViews[0].Team = -1;
    FlyingRound.ShotViews[0].Fade = 230;
    TestTrue(TEXT("Fading rounds use the confirmed clock"), RecoveringRound.ShotPosition(0).IsZero());
    FMatchFrame SpentBefore, SpentNow;
    SpentBefore.Tick = 5006; SpentNow.Tick = 5008;
    SpentBefore.Shots.Add({1520, -1675}); SpentNow.Shots.Add({1557, -1700});
    SpentBefore.ShotViews.SetNum(1);
    auto& Spent = SpentBefore.ShotViews[0];
    Spent.Id = 1062; Spent.Born = 4927; Spent.Style = 0; Spent.Team = 0; Spent.Direction = 232;
    SpentNow.ShotViews = SpentBefore.ShotViews;
    SpentNow.ShotViews[0].Fade = 254;
    SpentNow.Players.Add(SpentNow.Shots[0]);
    const auto Tail = Skirmball::RemoteShotMotion::Observe(SpentBefore, 0, SpentNow, 0);
    TArray<Skirmball::RemoteShotMotion::FTravel> SpentTravel{Tail};
    FMatchView InterruptedFade{SpentNow, SpentNow, double(SpentNow.Tick), 0.f};
    InterruptedFade.ToShotTravel = SpentTravel;
    InterruptedFade.MotionTick += 6.;
    const auto Fading = InterruptedFade.Projectile(0);
    TestTrue(TEXT("A confirmed spent round crosses a nearby runner on its harmless terminal flight"),
        (Fading.Ground - FVector2D(16.66, -17.74)).Size() < .04);
    TestTrue(TEXT("The visible opacity follows the native six-tick fade within byte quantization uncertainty"),
        FMath::Abs(Fading.Opacity * 255.f - 203.f) < 11.f);
    TestEqual(TEXT("An exhausted fade becomes transparent"), Skirmball::RemoteShotMotion::RemainingOpacity(1, 6.), 0.f);
    TestEqual(TEXT("A new fade sample begins at its exact received intensity"), Skirmball::RemoteShotMotion::RemainingOpacity(184, 0.), 184 / 255.f);
    // The referee removed round 1266 between ticks 6670 and 6671 at the upper rail.
    SpentBefore.Tick = 6668; SpentNow.Tick = 6670;
    SpentBefore.Shots[0] = {-2394, 2043}; SpentNow.Shots[0] = {-2408, 2085};
    SpentBefore.ShotViews[0].Fade = 240; SpentNow.ShotViews[0].Fade = 217;
    TArray<Skirmball::RemoteShotMotion::FTravel> AtRail{Skirmball::RemoteShotMotion::Observe(SpentBefore, 0, SpentNow, 0)};
    FMatchView RailFade{SpentNow, SpentNow, double(SpentNow.Tick), 0.f};
    RailFade.ToShotTravel = AtRail;
    RailFade.MotionTick += .2;
    TestTrue(TEXT("A spent round still approaching the rail remains visible"), RailFade.Projectile(0).Opacity > 0.f);
    RailFade.MotionTick = RailFade.Tick + 1.06467;
    TestEqual(TEXT("A spent round that reached the rail disappears during a packet gap"), RailFade.Projectile(0).Opacity, 0.f);
    FlyingRound.ShotViews[0].Fade = 255;
    FlyingRound.ShotViews[0].Born = BeforeRound.ShotViews[0].Born = uint16(FlyingRound.Tick - 1200);
    TestTrue(TEXT("The remaining weapon range limits unconfirmed travel"),
        Skirmball::RemoteShotMotion::Observe(BeforeRound, 0, FlyingRound, 0).SafeTicks == 0.);
    FlyingRound.Shots[0] = {10000, 0}; BeforeRound.Shots[0] = {9978, 0};
    FlyingRound.ShotViews[0].Born = BeforeRound.ShotViews[0].Born = uint16(BeforeRound.Tick - 12);
    TestTrue(TEXT("The court boundary prevents visual overrun"),
        Skirmball::RemoteShotMotion::Observe(BeforeRound, 0, FlyingRound, 0).SafeTicks == 0.);
    A.Robots = {{100, 0}, {400, 0}}; B.Robots = {{800, 0}, {900, 0}};
    A.RobotViews.SetNum(2); B.RobotViews.SetNum(2);
    A.RobotViews[0].Id = 4; A.RobotViews[1].Id = 7; A.RobotViews[1].Direction = 254;
    B.RobotViews[0].Id = 7; B.RobotViews[1].Id = 13; B.RobotViews[0].Direction = 2;
    const FMatchView Fleet{A, B, 65536., .5f, &Lookup, &Lookup};
    TestEqual(TEXT("Departing robot holds until its disappearance"), Fleet.RobotPosition(0).X, 1.);
    TestEqual(TEXT("Surviving robot follows its ID"), Fleet.RobotPosition(1).X, 6.);
    TestEqual(TEXT("Turning robot crosses the heading seam by the short arc"), Fleet.RobotDegrees(1), 360.f);
    FMatchFrame Departing, Arriving;
    Departing.Tick = 50;
    Departing.RobotViews.AddDefaulted_GetRef().Id = 24;
    Departing.Robots.Add({0, 0});
    Arriving = Departing;
    Arriving.Tick += 3;
    Arriving.Robots[0] = {30, 0};
    const auto Coast = Skirmball::RemoteRobotMotion::Observe(Departing, 0, Arriving, 0);
    TestTrue(TEXT("A moving robot spends at most 22 cm beyond a received sample"), Coast.Equals({.22, 0.}, .00001));
    TArray<FVector2D> Offsets{Coast};
    FMatchView EmptyBuffer{Arriving, Arriving, double(Arriving.Tick), 0.f};
    EmptyBuffer.FromRobotCoast = EmptyBuffer.ToRobotCoast = Offsets;
    EmptyBuffer.MotionTick += 6.;
    TestTrue(TEXT("The visible robot continues on its own stable identity during a short outage"),
        EmptyBuffer.RobotPosition(0).Equals({.52, 0.}, .00001));
    EmptyBuffer.MotionTick += 20.;
    TestTrue(TEXT("A longer outage cannot continue advancing the robot"), EmptyBuffer.RobotPosition(0).Equals({.52, 0.}, .00001));
    FMatchFrame NextFleetFrame = Arriving;
    NextFleetFrame.Tick += 4;
    NextFleetFrame.Robots[0] = {70, 0};
    FMatchView StartOfRefill{Arriving, NextFleetFrame, double(Arriving.Tick), 0.f};
    StartOfRefill.FromRobotCoast = StartOfRefill.ToRobotCoast = Offsets;
    StartOfRefill.MotionTick = EmptyBuffer.MotionTick;
    TestEqual(TEXT("A refill opens at the same drawn point"), StartOfRefill.RobotPosition(0), EmptyBuffer.RobotPosition(0));
    Arriving.RobotViews[0].Pose = 8;
    TestTrue(TEXT("A stopped robot cannot receive a travel offset"),
        Skirmball::RemoteRobotMotion::Observe(Departing, 0, Arriving, 0).IsZero());
    Arriving.RobotViews[0].Pose = 0;
    Arriving.RobotViews[0].Id = 38;
    TestTrue(TEXT("A new robot cannot inherit the departing body's trajectory"),
        Skirmball::RemoteRobotMotion::Observe(Departing, 0, Arriving, 0).IsZero());

    B.Carrier = 0;
    TestEqual(TEXT("Possession changes only at the authoritative boundary"), (FMatchView{A, B, 65536., .5f}).BallPosition().X, 1.);
    B.BallHistory.Add(B.CurrentBall());
    B.BallHistory[0].At = {210,0};
    // The carrier changes between snapshots, exactly as the short gesture stamp wraps through zero.
    FMatchFrame BeforeCatch = A, AfterCatch = B;
    BeforeCatch.Gestures.SetNum(1);
    AfterCatch.Gestures.SetNum(1);
    auto& Contact = AfterCatch.Gestures[0];
    Contact.Effects = FChallengerGesture::BallContact | FChallengerGesture::HandReception;
    Contact.LastThrow = 0;
    Contact.Contact = {211, -9};
    Contact.ContactYaw = -715;
    const auto Before = FMatchView{BeforeCatch, AfterCatch, 65535.75, .375f};
    const auto After = FMatchView{BeforeCatch, AfterCatch, 65536.5, .75f};
    TestFalse(TEXT("No anticipation of the receiving hand"), Before.HandlingGesture(0).HasBallContact());
    TestTrue(TEXT("A confirmed hand reception uses the incoming world point and yaw"),
        After.HandlingGesture(0).HasBallContact() && !After.HandlingGesture(0).IsGroundPickup() &&
        After.HandlingGesture(0).Contact == FIntPoint(211, -9) && After.HandlingGesture(0).ContactYaw == -715);
    TestEqual(TEXT("The catch remains half a tick old across wrap"), After.Age(After.HandlingGesture(0).LastThrow), .5f / 60.f);
    Contact.Effects = FChallengerGesture::BallContact;
    TestTrue(TEXT("The previously shipped ground pickup retains its own animation"), After.HandlingGesture(0).IsGroundPickup());
    Contact.LastThrow = 65534;
    TestFalse(TEXT("A stale contact cannot animate a new reception"), After.HandlingGesture(0).HasBallContact());

    const FMatchView Reception{A, B, 65536.5, .75f};
    TestEqual(TEXT("A missed reception is displayed at its real tick"), int(Reception.Ball.State.Carrier), 0);
    TestEqual(TEXT("Received ball motion resumes between the recovered ticks"), Reception.BallPosition().X, 2.55, .00001);

    // The severe observer had two fresh ticks here but its next half-tick drawing stayed on screen for 34 ms.
    FMatchFrame RefillStart, RefillEnd;
    RefillStart.Tick = 5463;
    RefillEnd.Tick = 5465;
    FMatchView Refill{RefillStart, RefillEnd, 5463.01932, .00966f};
    Refill.MotionTick = 5463.50106;
    Refill.RefillRate = .062;
    double Deadline = Refill.MotionTick;
    int IntermediateDrawings = 0;
    for (int I = 0; I < 24; ++I)
    {
        const double Next = Refill.NextDrawingDeadline(Deadline, .5, true);
        if (!TestTrue(TEXT("Each raster deadline moves forward during a refill"), Next > Deadline)) { return false; }
        Deadline = Next;
        const double Confirmed = Refill.ConfirmedTickForDrawing(Next);
        if (Confirmed >= 5463.5 - .000001)
        {
            TestEqual(TEXT("The authored half-tick boundary is preserved"), Confirmed, 5463.5, .000001);
            break;
        }
        ++IntermediateDrawings;
    }
    TestEqual(TEXT("The recorded half-tick spans four display exposures at 120 Hz"), IntermediateDrawings, 3);
    TestEqual(TEXT("A settled 120 Hz grid needs no extra drawings"),
        Refill.ConfirmedTickForDrawing(Refill.NextDrawingDeadline(Refill.MotionTick, .5, false)), 5463.5, .000001);
    TestEqual(TEXT("A resting shopper keeps the 30 Hz grid during recovery"),
        Refill.ConfirmedTickForDrawing(Refill.NextDrawingDeadline(Refill.MotionTick, 2., true)), 5464., .000001);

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
        TestEqual(TEXT("Rejected older receipts cannot shorten the drawing span"), Sample.NewestReceivedTick, Frame.Tick);
        const auto Prepared = History.DrawingAt(Frame, Sample, Sample.LastPreparedMotionTick(false));
        const auto FullSpan = History.DrawingAt(Frame, Sample, Sample.LastPreparedMotionTick());
        TestEqual(TEXT("The upper drawing deadline matches the sampled gait clock"), FullSpan.MotionTick, Sample.LastPreparedMotionTick());
        TestTrue(TEXT("Wider pose preparation never needs a future receipt"),
            Sample.ConfirmedTickForDrawing(FullSpan.MotionTick) <= Frame.Tick + .00001 ||
            FMath::IsNearlyEqual(FullSpan.MotionTick, Sample.MotionTick));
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
    const auto PreparedFrontier = Gap.DrawingAt(Runner, Frontier, Frontier.LastPreparedMotionTick());
    TestTrue(TEXT("Preparation can use the newest confirmed pose at the end of a short interval"),
        Frontier.MotionTick >= Runner.Tick || (PreparedFrontier.MotionTick >= Frontier.MotionTick &&
        PreparedFrontier.MotionTick <= Runner.Tick && PreparedFrontier.Tick <= Runner.Tick));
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
    const auto Future = Gap.DrawingAt(Runner, Rejoined, Rejoined.LastPreparedMotionTick());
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
    FRemoteMatchHistory Impaired;
    Runner.Carrier = -1;
    Runner.Gestures[0].MoveX = 127;
    Runner.Players[0] = {-1000, -1000};
    Runner.Velocities[0] = {600, 0};
    for (int I = 0; I <= 16; ++I)
    {
        Runner.Tick = 200 + 8 * I;
        Impaired.Receive(Runner, I * 8. / 60.);
        Impaired.Sample(Runner, I * 8. / 60.);
    }
    const double LastArrival = 16. * 8. / 60.;
    for (int I = 1; I <= 70; ++I) { Impaired.Sample(Runner, LastArrival + I / 144.); }
    const auto Starved = Impaired.Sample(Runner, LastArrival + .49);
    TestTrue(TEXT("A jittery link allows the suit to settle beyond six ticks"), Starved.MotionTick > Runner.Tick + 6.);
    TestTrue(TEXT("The extended gait stops within its measured horizon"), Starved.MotionTick <= Runner.Tick + 15.);
    TestEqual(TEXT("An unconfirmed ball never moves while the gait settles"), Starved.BallPosition().X, -12.);
    TestTrue(TEXT("A settling gait has no more than two velocity ticks of world travel"),
        Starved.Player(0).Position.X <= -9.8f + .0001f && Starved.Player(0).Move.X < .99f);

    const double LastGait = Starved.MotionTick;
    Runner.Tick += 3;
    Impaired.Receive(Runner, LastArrival + .62);
    const auto Resumed = Impaired.Sample(Runner, LastArrival + .62);
    TestTrue(TEXT("A late packet behind the last cosmetic gait cannot rewind the suit"), Resumed.MotionTick >= LastGait);
    Runner.Tick += 4;
    Impaired.Receive(Runner, LastArrival + .67);
    const auto Refilled = Impaired.Sample(Runner, LastArrival + .67);
    TestTrue(TEXT("Starting the playout clock again preserves the last gait"), Refilled.MotionTick >= Resumed.MotionTick);
    Frame.Tick += 120;
    History.Receive(Frame, 4.);
    const auto Recovered = History.Sample(Frame, 4.);
    TestEqual(TEXT("Recovery starts a fresh interval after an outage"), Recovered.Tick, double(Frame.Tick));
    const auto Advancing = History.Sample(Frame, 4.025);
    TestTrue(TEXT("An established viewer animates during the first post-outage packet interval"),
        Advancing.MotionTick > Recovered.MotionTick);
    TestEqual(TEXT("The confirmed event clock waits for another server frame"), Advancing.Tick, Recovered.Tick);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballRemoteBallClockTest, "Skirmball.Network.ConfirmedPlayout",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballRemoteBallClockTest::RunTest(const FString&)
{
    FRemoteMatchHistory History;
    FMatchFrame Frame;
    Frame.BallFlight = 4;
    double FirstGround = 0., SecondGround = 0., PreviousTick = 0., PreviousSpeed = 0.;
    for (int Step = 0; Step <= 650; ++Step)
    {
        const double Now = Step / 240.;
        // Four referee ticks per update. Stop delivery for a quarter second during the shot.
        if ((Step <= 560 || Step >= 624) && Step % 16 == 0)
        {
            Frame.Tick = 100 + Step / 4;
            Frame.Ball.X = int32(Frame.Tick) * 50;
            Frame.BallHistory.Reset();
            for (int Age = FMatchFrame::PreviousBallTicks; Age > 0; --Age)
            {
                auto Prior = Frame.CurrentBall();
                Prior.At.X -= Age * 50;
                Frame.BallHistory.Add(Prior);
            }
            History.Receive(Frame, Now);
        }
        const auto View = History.Sample(Frame, Now);
        const double Speed = (View.Tick - PreviousTick) * 4.;
        if (Step >= 624)
        {
            TestTrue(TEXT("A referee refill resumes from the visible speed without an instant jump"),
                Speed >= 0. && Speed <= PreviousSpeed + 12. / 240. + .00001);
        }
        if (Step == 645) { TestTrue(TEXT("The confirmed shot returns to normal speed after the refill"), Speed > .95); }
        PreviousTick = View.Tick;
        PreviousSpeed = Speed;
        if (Step == 596) { FirstGround = View.BallPosition().X; }
        if (Step == 600) { SecondGround = View.BallPosition().X; }
        if (Step == 620)
        {
            TestEqual(TEXT("An empty buffer holds at the last confirmed tick"), View.Tick, double(Frame.Tick));
            TestEqual(TEXT("A stalled shot keeps its confirmed flight phase"), View.Ball.State.Flight, Frame.BallFlight);
        }
    }
    TestTrue(TEXT("The last buffered flight samples still move after 150 ms without an update"),
        SecondGround > FirstGround + .1 && SecondGround < Frame.Ball.X * .01);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballRemoteRejoinTest, "Skirmball.Network.RemoteRunnerRejoin",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballRemoteRejoinTest::RunTest(const FString&)
{
    // Two pairs of received endpoints from degraded 4v4 matches. The old four-metre cut froze the runner.
    FMatchFrame Earlier, Later;
    Earlier.Tick = 2569;
    Earlier.Players = {{1720,449}};
    Earlier.Pose = {3};
    Earlier.Gestures.SetNum(1);
    Earlier.Heading = {0};
    Later = Earlier;
    Later.Tick = 2583;
    Later.Players[0] = {2038,717};
    auto SampleRunner = [&](double At) {
        return FMatchView{Earlier, Later, At, float((At - Earlier.Tick) / (Later.Tick - Earlier.Tick))}.Player(0).Position;
    };
    TestEqual(TEXT("A confirmed dash longer than four metres reaches its middle on time"),
        SampleRunner(2576).X, 18.79f, .012f);
    Earlier.Tick = 2162;
    Earlier.Players[0] = {2590,51};
    Later.Tick = 2169;
    Later.Players[0] = {2139,86};
    auto& Boundary = Later.Gestures[0];
    Boundary.Boundary = 3;
    Boundary.RecoilTick = 2163;
    Boundary.TrailEndTick = 2186;
    Boundary.RecoilStart = {2595,48};
    Boundary.RecoilEnd = Later.Players[0];
    TestEqual(TEXT("The confirmed recoil starts at contact"), SampleRunner(2163).X, 25.95f, .001f);
    TestEqual(TEXT("The runner brakes during the confirmed recoil"), SampleRunner(2166).X, 23.39f, .18f);
    TestEqual(TEXT("An irregular delivery interval ends at the exact referee position"), SampleRunner(2169).X, 21.39f, .001f);
    // A contact at the first 120 Hz rule step can leave the suit half a metre from the wall by tick end.
    Earlier.Tick = 5407;
    Earlier.Players[0] = {586,-86};
    Later.Tick = 5409;
    Later.Players[0] = {623,-94};
    Boundary.RecoilStart = {576,-87};
    Boundary.RecoilEnd = Later.Players[0];
    Boundary.RecoilTick = 5409;
    Boundary.TrailEndTick = 5433;
    TestEqual(TEXT("The confirmed contact precedes the recoil already present in the last snapshot"),
        SampleRunner(5408.5).X, 5.76f, .001f);
    TestTrue(TEXT("The runner leaves the wall during the last half tick"), SampleRunner(5408.812).X > 6.03f);
    TestEqual(TEXT("Crossing the confirmed snapshot preserves the ground position"),
        SampleRunner(5408.9999).X, SampleRunner(5409).X, .001f);
    Earlier.Tick = 4865;
    Earlier.Players[0] = {150,669};
    Later.Tick = 4875;
    Later.Players[0] = {240,674};
    Boundary.Boundary = 0;
    Later.LastGoal = 4866;
    TestEqual(TEXT("A goal leaves the running Challenger in motion"), SampleRunner(4874.78932).X, 2.381f, .001f);
    Later.Pose[0] |= 4;
    TestEqual(TEXT("Locker transfers stay discrete"), SampleRunner(4874.).X, 1.5f, .001f);
    Later.Pose[0] = 3;
    Later.Gestures[0].Effects = 128;
    TestEqual(TEXT("Ambulance pickup does not interpolate between different attachment states"), SampleRunner(4874.).X, 1.5f, .001f);

    // The defender moved 1.78 m before the KO at 2598. The next received world frame was 2600.
    Earlier.Tick = 2595;
    Earlier.Players[0] = {740,-122};
    Later.Tick = 2600;
    Later.Players[0] = {916,-151};
    Later.Gestures[0].Effects = 64;
    Later.Gestures[0].KnockoutAt = Later.Players[0];
    Later.Gestures[0].KnockoutTick = 2598;
    TestTrue(TEXT("A later knockout preserves the defender's final approach"),
        SampleRunner(2596.955).X > SampleRunner(2596.527).X + .20f);
    TestEqual(TEXT("The defender reaches the recorded fall location on the KO tick"), SampleRunner(2598).X, 9.16f, .001f);
    const auto FallVisible = [&](double At) {
        const FMatchView View{Earlier, Later, At, float((At - Earlier.Tick) / (Later.Tick - Earlier.Tick))};
        return (View.PlayerGesture(0).Effects & 64) != 0;
    };
    TestFalse(TEXT("The remote impact stays hidden before the confirmed KO"), FallVisible(2597.99));
    TestTrue(TEXT("The impact and fall are visible at the confirmed KO"), FallVisible(2598));
    TestEqual(TEXT("The fallen defender stays on the confirmed spot"), SampleRunner(2599.7).X, 9.16f, .001f);

    // Match the observed 41-tick delivery gap with the last drawing stopped short of the newer ground position.
    FMatchFrame Runner;
    Runner.Players = {{-200, 0}};
    Runner.Velocities = {{600, 0}};
    Runner.Pose = {2};
    Runner.Heading = {0};
    Runner.Gestures.SetNum(1);
    FRemoteMatchHistory History;
    for (int I = 0; I <= 30; ++I)
    {
        Runner.Tick = 100 + I;
        History.Receive(Runner, I / 60.);
        History.Sample(Runner, I / 60.);
    }
    const double Arrival = .5 + 41. / 60.;
    const auto Before = History.Sample(Runner, Arrival - .001).Player(0).Position;
    FMatchFrame Return = Runner;
    Return.Tick += 41;
    Return.Players[0] = {65, 0};
    Return.Velocities[0] = {0, 0};
    Return.Ball = {725, 0};
    for (int Case = 0; Case < 7; ++Case)
    {
        auto New = Return;
        auto Playback = History;
        switch (Case)
        {
        case 1: New.LastGoal = New.Tick; break;
        case 2: New.Carrier = 0; break;
        case 3:
            New.Gestures[0].Effects |= 64;
            New.Gestures[0].KnockoutTick = uint16(New.Tick - 1);
            break;
        case 4: New.Pose[0] |= 1; break;
        case 5: New.Players[0].X += 200; break;
        case 6: New.Gestures[0].Boundary = 1; break;
        default: break;
        }
        Playback.Receive(New, Arrival);
        const auto First = Playback.Sample(New, Arrival);
        const float Confirmed = New.Players[0].X * .01f;
        TestEqual(TEXT("The ball is shown at its new confirmed position immediately"), First.BallPosition().X, 7.25);
        if (Case)
        {
            TestEqual(TEXT("Goal, possession, KO, dash, large warp and boundary recoil take effect immediately"),
                First.Player(0).Position.X, Confirmed, .001f);
            continue;
        }
        TestEqual(TEXT("An ordinary running position stays continuous when the stream rejoins"),
            First.Player(0).Position.X, Before.X, .001f);
        const float Halfway = Playback.Sample(New, Arrival + .125).Player(0).Position.X;
        TestTrue(TEXT("Runner correction progresses even before another referee packet"), Halfway > Before.X && Halfway < Confirmed);
        TestEqual(TEXT("The rejoin finishes within 250 ms"), Playback.Sample(New, Arrival + .251).Player(0).Position.X,
            Confirmed, .001f);
    }

    // Foreground seat zero travelled just over three metres while ticks 4788–4825 were missing.
    // Rebuild the ordinary endpoints at the real court location. The ball remains owned by another seat.
    FRemoteMatchHistory LongGap;
    Runner.Players.Append({{-800, 200}, {-300, 1000}, {53, -1181}});
    Runner.Velocities.SetNum(4);
    Runner.Pose.SetNum(4);
    Runner.Heading.SetNum(4);
    Runner.Gestures.SetNum(4);
    Runner.Players[0] = {229, -57};
    Runner.Velocities[0] = {100, 350};
    Runner.Carrier = 3;
    for (int I = 0; I <= 30; ++I)
    {
        Runner.Tick = 4757 + I;
        LongGap.Receive(Runner, I / 60.);
        LongGap.Sample(Runner, I / 60.);
    }
    const double Refill = .5 + 39. / 60.;
    const auto LastSeen = LongGap.Sample(Runner, Refill - .001).Player(0).Position;
    Runner.Tick = 4826;
    Runner.Players[0] = {515, 82};
    Runner.Velocities[0] = {0, 0};
    LongGap.Receive(Runner, Refill);
    const auto Reappearing = LongGap.Sample(Runner, Refill).Player(0).Position;
    TestTrue(TEXT("A confirmed ordinary run across a 39-tick gap keeps the previous visible centre on arrival"),
        (Reappearing - LastSeen).LengthSquared() < .00001f);
    const auto Joined = LongGap.Sample(Runner, Refill + .3).Player(0).Position;
    TestEqual(TEXT("The long rejoin reaches the observed runner position"), Joined.X, 5.15f, .001f);
    TestEqual(TEXT("The long rejoin reaches the observed lateral position"), Joined.Y, .82f, .001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballBallLaunchTest, "Skirmball.Network.ConfirmedBallLaunch",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballBallLaunchTest::RunTest(const FString&)
{
    // Five display frames from a lost release in the eight-connection pessimistic fixture.
    FMatchFrame Held, Flying;
    Held.Tick = 3802;
    Held.Carrier = 6;
    Held.Ball = {-207, 732};
    Flying.Tick = 3812;
    Flying.Carrier = -1;
    Flying.BallLaunchTick = 3803;
    Flying.BallFlight = 4;
    Flying.BallHistory.SetNum(FMatchFrame::PreviousBallTicks);
    for (int I = 0; I < Flying.BallHistory.Num(); ++I)
    {
        auto& Sample = Flying.BallHistory[I];
        Sample.Flight = 4;
        Sample.Carrier = -1;
        Sample.At = {-394 - 89 * I, 685 - 23 * I};
        Sample.Height = uint16(15 + I * 8);
    }
    const auto ViewAt = [&](double Tick) {
        return FMatchView{Held, Flying, Tick, float((Tick - Held.Tick) / (Flying.Tick - Held.Tick))}.Ball;
    };
    TestEqual(TEXT("The ball is held before release"), int(ViewAt(3802.99).State.Carrier), 6);
    TestEqual(TEXT("Release is visible at its confirmed tick"), int(ViewAt(3803.).State.Flight), 4);
    TestEqual(TEXT("Recovered launch position"), ViewAt(3803.).Ground.X, -2.1653, .015);
    TestEqual(TEXT("Recovered height stays above ground"), ViewAt(3803.).Height, 0.f);
    TestEqual(TEXT("Between lost samples the ball travels continuously"), ViewAt(3804.5).Ground.X, -3.50, .015);
    TestEqual(TEXT("The observed sample is unchanged"), ViewAt(3805.).Ground.X, -3.94, .0001);

    Held.Tick += 61733;
    Flying.Tick += 61733;
    Flying.BallLaunchTick = 0;
    TestEqual(TEXT("Launch survives the 16-bit timestamp wrap"), int(ViewAt(65536.).State.Flight), 4);
    Flying.BallLaunchTick = 65534;
    TestEqual(TEXT("An older launch cannot release the current carrier"), int(ViewAt(65536.).State.Carrier), 6);
    Flying.BallLaunchTick = 0;
    Flying.BallHistory[1].Flight = 0;
    TestEqual(TEXT("A rebound cannot be projected backwards as a shot"), int(ViewAt(65536.).State.Carrier), 6);
    Flying.BallHistory[1].Flight = 4;
    Flying.LastGoal = Flying.Tick;
    TestEqual(TEXT("Goal transitions keep the two possessions separate"), int(ViewAt(65536.).State.Carrier), 6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballBallChargeTest, "Skirmball.Network.ConfirmedCharge",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballBallChargeTest::RunTest(const FString&)
{
    FMatchFrame Idle, Charging;
    Idle.Tick = 2831;
    Idle.Carrier = 3;
    Charging.Tick = 2841;
    Charging.Carrier = 3;
    Charging.BallHistory.SetNum(FMatchFrame::PreviousBallTicks);
    for (auto& Sample : Charging.BallHistory)
    {
        Sample.Carrier = 3;
        Sample.Charge = 1;
    }
    auto& First = Charging.BallHistory[0];
    First.Power = 20; // Six of the 78 rule steps to full power at tick 2834.
    const auto SampleAt = [&](double At) {
        return FMatchView{Idle, Charging, At, float((At - Idle.Tick) / (Charging.Tick - Idle.Tick))}.Ball;
    };
    TestEqual(TEXT("Before the input the carrier is idle"), int(SampleAt(2831.99).State.Charge), 0);
    TestEqual(TEXT("The confirmed windup spans the two missing ticks"), int(SampleAt(2832.).State.Charge), 1);
    TestEqual(TEXT("Power advances continuously toward the confirmed meter"), SampleAt(2833.).Power, 4.f / 78.f, .001f);
    TestEqual(TEXT("The received meter remains exact"), SampleAt(2834.).Power, 20.f / 255.f, .0001f);
    First.Power = 3;
    TestEqual(TEXT("One held substep cannot establish a prior windup"), int(SampleAt(2833.99).State.Charge), 0);
    First.Power = 20;
    First.Carrier = 5;
    TestEqual(TEXT("Another carrier cannot backdate the windup"), int(SampleAt(2833.).State.Charge), 0);
    First.Carrier = 3;
    Charging.LastGoal = 2833;
    TestEqual(TEXT("A restart splits the two possessions"), int(SampleAt(2833.).State.Charge), 0);

    // In the severe-observer capture, a pass wind-up began and ended between two delivered frames.
    FMatchFrame Old, New;
    Old.Tick = 2544;
    Old.Carrier = 6;
    New.Tick = 2571;
    New.Carrier = 6;
    New.HomeSize = 4;
    New.Players.Init(FIntPoint::ZeroValue, 8);
    New.Velocities.Init(FIntPoint::ZeroValue, 8);
    New.Status.Init(100, 8);
    New.Heading.Init(0, 8);
    New.Pose.Init(0, 8);
    New.Equipment.Init(0, 8);
    New.Gestures.SetNum(8);
    New.Receipts.Init(2540u, 8);
    New.BallHistory.Init(New.CurrentBall(), FMatchFrame::PreviousBallTicks);
    FBallViewSample Held = Old.CurrentBall(), Winding = Held;
    Winding.Charge = 1;
    Winding.Power = 3;
    New.BallPhaseSamples = {{2553, Held}, {2554, Winding}, {2559, Winding}, {2560, Held}};
    const auto Phase = [&](double At) { return FMatchView{Old, New, At, 0.f}.Ball.State.Charge; };
    TestEqual(TEXT("A recovered wind-up cannot start early"), int(Phase(2553.99)), 0);
    TestEqual(TEXT("An entire lost wind-up reappears on the correct tick"), int(Phase(2554.)), 1);
    TestEqual(TEXT("The last confirmed charging step stays charged"), int(Phase(2559.99)), 1);
    TestEqual(TEXT("A cancelled pass clears at its own step"), int(Phase(2560.)), 0);

    TArray<uint8> Encoded;
    FMemoryWriter Writer(Encoded);
    bool Success = false;
    New.NetSerialize(Writer, nullptr, Success);
    TestTrue(TEXT("Serializes phase edges outside the seven dense ball ticks"), Success);
    FMemoryReader Reader(Encoded);
    FMatchFrame Decoded;
    Decoded.NetSerialize(Reader, nullptr, Success);
    TestTrue(TEXT("Reads the phase extension"), Success);
    TestEqual(TEXT("Four sparse endpoints crossed the wire"), Decoded.BallPhaseSamples.Num(), 4);
    if (Decoded.BallPhaseSamples.Num() == 4)
    {
        TestEqual(TEXT("Charge survives transport"), int(Decoded.BallPhaseSamples[1].Ball.Charge), 1);
        TestEqual(TEXT("Exact release tick survives transport"), Decoded.BallPhaseSamples[3].Tick, 2560u);
    }
    return true;
}
#endif
