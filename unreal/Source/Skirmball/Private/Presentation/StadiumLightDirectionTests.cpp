#if WITH_DEV_AUTOMATION_TESTS
#include "StadiumLightDirection.h"
#include "../Match/SportCourt.h"
#include "../Network/MatchFrame.h"
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballLightDirectionTest, "Skirmball.Stadium.LightDirection",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballLightDirectionTest::RunTest(const FString&)
{
    constexpr int TestRosterSize = 8;
    FMatchFrame Frame;
    Frame.Tick = 140;
    Frame.LastScorer = 0;
    Frame.LastGoal = 60;
    Frame.Home = 1;
    Frame.GoalY = 250;
    Frame.LeadingDefender = 7;
    Frame.GoalFinisher = 2;
    Frame.GoalAssistant = 1;
    Frame.Players.SetNumZeroed(TestRosterSize);
    Frame.Velocities.SetNumZeroed(TestRosterSize);
    Frame.Status.SetNumZeroed(TestRosterSize);
    Frame.Heading.SetNumZeroed(TestRosterSize);
    Frame.Pose.SetNumZeroed(TestRosterSize);
    Frame.Equipment.SetNumZeroed(TestRosterSize);
    Frame.Gestures.SetNum(TestRosterSize);
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes);
    bool Valid = false;
    Frame.NetSerialize(Writer, nullptr, Valid);
    if (!TestTrue(TEXT("Authority writes the follow targets"), Valid)) { return false; }
    FMemoryReader Reader(Bytes);
    FMatchFrame Received;
    Received.NetSerialize(Reader, nullptr, Valid);
    if (!TestTrue(TEXT("Client reads the follow targets"), Valid)) { return false; }
    TestEqual(TEXT("Defender survives transport"), Received.LeadingDefender, Frame.LeadingDefender);
    TestEqual(TEXT("Finisher survives transport"), Received.GoalFinisher, Frame.GoalFinisher);
    TestEqual(TEXT("Assistant survives transport"), Received.GoalAssistant, Frame.GoalAssistant);

    float Channels[20 * 4] {};
    FVector2D At[TestRosterSize] {};
    At[0] = {2,3}; At[1] = {7,8}; At[2] = {10,11}; At[7] = {-4,-5};
    FStadiumLightDirection Play;
    Play.Apply(Channels, Received, At, 0, 1.f, 8.f, 0.f);
    TestEqual(TEXT("Carrier under the warm beam"), Channels[14*4], 2.f);
    TestEqual(TEXT("Leading defender under the cool beam"), Channels[16*4+1], -5.f);
    TestEqual(TEXT("Cool beam gain"), Channels[17*4+3], .9f);
    Play.Apply(Channels, Received, At, -1, .05f, 8.f, 0.f);
    TestEqual(TEXT("A missing carrier fades the beam"), Channels[15*4+3], .7f, .00001f);
    TestEqual(TEXT("The fading beam holds its last position"), Channels[14*4], 2.f);

    FStadiumLightDirection Goal;
    Channels[3] = 1.f;
    Goal.Apply(Channels, Received, At, -1, .25f, .25f, 0.f);
    TestEqual(TEXT("Goal spots find the finisher and assistant"), Channels[14*4], 10.f);
    TestEqual(TEXT("Assistant spot"), Channels[16*4], 7.f);
    TestEqual(TEXT("Goal lowers the court wash"), Channels[3], .7f, .00001f);
    TestEqual(TEXT("Aqua incident channel"), Channels[2*4+1], .89f, .00001f);
    Received.GoalAssistant = Received.GoalFinisher = -1;
    FStadiumLightDirection Uncredited;
    Uncredited.Apply(Channels, Received, At, -1, .25f, .25f, 0.f);
    TestEqual(TEXT("Uncredited goal follows the crossing point"), Channels[14*4], Skirmball::FSportCourt::GoalLine()+.37f, .0001f);
    TestEqual(TEXT("Both lamps follow the crossing without a scorer"), Channels[16*4+1], 2.5f);
    Received.bFinished = true;
    Received.Home = 1;
    Received.Away = 2;
    Channels[3] = 1.f;
    Goal.Apply(Channels, Received, At, -1, .25f, 10.f, 3.f);
    TestEqual(TEXT("Regulation victory uses the winning team's red"), Channels[2*4], 1.f);
    TestEqual(TEXT("Victory lifts the floor gain"), Channels[3], 1.18f, .00001f);
    return true;
}
#endif
