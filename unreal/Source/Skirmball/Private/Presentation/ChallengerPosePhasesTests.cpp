#if WITH_DEV_AUTOMATION_TESTS
#include "ChallengerPosePhases.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballQueuedPosePhaseTest, "Skirmball.Network.QueuedChallengerAction",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballQueuedPosePhaseTest::RunTest(const FString&)
{
    FChallengerPosePhases Timeline;
    float Pose[32] {};
    Pose[0] = 5399.f / 60.f;
    Pose[15] = 1.f;
    Timeline.Record(Pose);
    Pose[0] = 5400.f / 60.f;
    Pose[15] = 0.f;
    Pose[26] = .001f;
    Timeline.Record(Pose);
    TestFalse(TEXT("Keep the already prepared fall on the carrier's release tick"), Timeline.NeedsCorrection(Pose));
    Pose[0] += .5f / 60.f;
    TestFalse(TEXT("The confirmed fallen phase remains available between ticks"), Timeline.NeedsCorrection(Pose));
    Pose[13] = -1.f;
    TestTrue(TEXT("An unanticipated rescue replaces the previous phase"), Timeline.NeedsCorrection(Pose));
    Timeline.Reset();
    Timeline.Record(Pose);
    Pose[15] = 1.f;
    TestTrue(TEXT("A changed hand assignment invalidates queued artwork"), Timeline.NeedsCorrection(Pose));
    return true;
}
#endif
