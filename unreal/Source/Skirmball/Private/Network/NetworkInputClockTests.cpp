#if WITH_DEV_AUTOMATION_TESTS
#include "NetworkInputClock.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballInputClockTest, "Skirmball.Network.InputCadence",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballInputClockTest::RunTest(const FString&)
{
    constexpr double Period = 1. / 60.;
    double Accumulated = 0.;
    const auto Update = [&](double Seconds)
    {
        Accumulated += Seconds;
        return Skirmball::SpendNetworkInputPeriod(Accumulated, Period);
    };
    int32 Commands = 0;
    for (int32 Cycle = 0; Cycle < 300; ++Cycle)
    {
        Commands += Update(2.2 * Period);
        Commands += Update(.4 * Period);
        Commands += Update(.4 * Period);
    }
    TestTrue(TEXT("Render jitter preserves the actual 60 Hz input count"), Commands >= 899 && Commands <= 900);
    Accumulated = 0.;
    TestTrue(TEXT("A stalled client sends one current command"), Update(24.1 * Period));
    TestFalse(TEXT("The stall does not build a backlog"), Update(.25 * Period));
    TestTrue(TEXT("Sampling resumes on the next deadline"), Update(.7 * Period));
    Accumulated = 0.;
    Commands = 0;
    for (int32 Frame = 0; Frame < 40; ++Frame) { Commands += Update(.251 * Period); }
    TestEqual(TEXT("An uncapped client cannot generate extra commands between deadlines"), Commands, 10);
    Accumulated = 0.;
    for (int32 Frame = 0; Frame < 20; ++Frame)
    {
        TestTrue(TEXT("A slow client still samples its new input every frame"), Update(2.05 * Period));
    }
    return true;
}
#endif
