#if WITH_DEV_AUTOMATION_TESTS
#include "MatchFrame.h"
#include "../Match/SportMatch.h"
#include "Misc/AutomationTest.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballRescueScanTest, "Skirmball.Network.AmbulanceScan",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballRescueScanTest::RunTest(const FString&)
{
    FMatchFrame Source, Received;
    Source.HomeSize = 1;
    Source.Players.Add(FIntPoint::ZeroValue);
    Source.Status.Add(0);
    Source.Pose.Add(0);
    Source.Heading.Add(0);
    Source.Equipment.Add(0);
    Source.Velocities.Add(FIntPoint::ZeroValue);
    Source.Gestures.AddDefaulted();
    Source.Robots.Add(FIntPoint(-469, -227));
    auto& Ambulance = Source.RobotViews.AddDefaulted_GetRef();
    Ambulance.Role = static_cast<uint8>(Skirmball::EFleetRole::Ambulance);
    Ambulance.ScanTarget = {650, -311};
    for (const auto Phase : {Skirmball::ERescuePhase::Pickup, Skirmball::ERescuePhase::Delivery})
    {
        Ambulance.RescuePhase = static_cast<uint8>(Phase);
        for (int Step = 0; Step <= Skirmball::FAmbulanceMission::ScanRuleSteps; ++Step)
        {
            Source.Tick = 65523 + Step / 2;
            Ambulance.ScanStep = Step;
            Ambulance.ScanBearing = (4095 + Step * 137) % FRobotAppearance::ScanBearingUnits;
            FBitWriter Packet(0, true);
            bool Complete = false;
            Source.NetSerialize(Packet, nullptr, Complete);
            if (!TestTrue(TEXT("Writes an independent transfer snapshot"), Complete)) { return false; }
            FBitReader Incoming(Packet.GetData(), Packet.GetNumBits());
            Received.NetSerialize(Incoming, nullptr, Complete);
            if (!TestTrue(TEXT("Reads exactly one transfer snapshot"), Complete && Incoming.GetBitsLeft() == 0 &&
                Received.RobotViews.Num() == 1 && Received.Tick == Source.Tick)) { return false; }
            const auto& Scan = Received.RobotViews[0];
            TestTrue(TEXT("Received rescue geometry and phase agree"), Scan.RescuePhase == Ambulance.RescuePhase &&
                Scan.ScanBearing == Ambulance.ScanBearing && Scan.ScanTarget == Ambulance.ScanTarget);
            for (const double TicksSinceSample : {-.5, 0., .25, .5, 7.})
            {
                const double Expected = FMath::Clamp((Step / 120. + TicksSinceSample / 60.) / .4, 0., 1.);
                TestTrue(TEXT("The beam advances from the authored half-tick through gaps and clock wrap"),
                    FMath::Abs(Expected - Scan.ScanProgress(TicksSinceSample)) < 1.e-6);
            }
        }
    }
    return true;
}
#endif
