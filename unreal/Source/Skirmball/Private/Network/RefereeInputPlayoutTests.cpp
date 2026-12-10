#include "RefereeInputPlayout.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "MatchController.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballRefereeInputPlayoutTest, "Skirmball.Network.RefereeInputPlayout",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballRefereeInputPlayoutTest::RunTest(const FString&)
{
    FSeatSample Applied;
    Applied.Sequence = UINT32_MAX - 2;
    Applied.X = 65;
    TArray<FSeatSample> Pending;
    for (uint32 Offset = 1; Offset <= 8; ++Offset)
    {
        auto& Same = Pending.Add_GetRef(Applied);
        Same.Sequence += Offset;
    }
    const auto Selected = [&]() { return Skirmball::RefereeInputPlayout::Select(Pending, Applied); };
    TestEqual(TEXT("Steady repeated input retains two buffered commands across sequence wrap"), Selected(), 6);
    Pending[3].Pressed = 4;
    Pending[3].Held = 4;
    Pending[4].Held = 4;
    Pending[5].Released = 4;
    TestEqual(TEXT("A charged shot begins on its own step"), Selected(), 3);
    FSeatSample Charging = Pending[3];
    TestEqual(TEXT("A timed hold cannot be shortened"), Skirmball::RefereeInputPlayout::Select(MakeArrayView(Pending).RightChop(4), Charging), 0);
    Pending[3].Pressed = Pending[3].Held = Pending[4].Held = Pending[5].Released = 0;
    Pending[2].FocusPressed = true;
    TestEqual(TEXT("A focus edge survives retirement"), Selected(), 2);
    Pending[2].FocusPressed = false;
    Pending[2].AimY = 1;
    TestEqual(TEXT("Even a one-unit change of aim gets its own step"), Selected(), 2);
    Pending[2].AimY = 0;
    Pending[2].Receiver = 3;
    TestEqual(TEXT("An explicit pass target survives retirement"), Selected(), 2);
    Pending[2].Receiver = 0;
    Applied.Focus = 255;
    TestEqual(TEXT("Ground targeting advances once per held step"), Selected(), 0);
    Applied.Focus = 0;
    TestEqual(TEXT("A short queue stays in order"), Skirmball::RefereeInputPlayout::Select(MakeArrayView(Pending).Left(2), Applied), 0);
    ++Pending[1].Sequence;
    TestEqual(TEXT("A hole in the redundant sequence cannot be crossed"), Selected(), 0);
    return true;
}
#endif
