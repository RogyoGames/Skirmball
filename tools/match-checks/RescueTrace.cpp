#include "SportMatch.h"
#include <fstream>
#include <iomanip>

int WriteRescueTrace(const char* Output, bool Optics)
{
    using namespace Skirmball;
    std::ofstream Trace(Output);
    Trace << std::setprecision(9);
    FSportMatch Match(2);
    FMatchPreparation Setup;
    Setup.Levels.fill(EAiLevel::Inactive);
    Match.ApplyPreparation(Setup);
    Match.Transport(0, {-13.f, 7.f}, false);
    Match.Transport(2, {18.f,-8.f}, false);
    bool Down[2]{}, Recovered[2]{}, Exited[2]{};
    unsigned Phases[2]{};
    for (int Step = 0; Step < 1200; ++Step)
    {
        for (int Team = 0; Team < 2; ++Team)
        {
            const auto& P = Match.Player(2 * Team);
            if (!Down[Team]) { Match.Fire(P.Position, {.1f,0}, -1, .05f, 0, .19f); }
        }
        Match.StepLocal({}, 15);
        for (int Team = 0; Team < 2; ++Team)
        {
            const auto& P = Match.Player(2 * Team);
            Down[Team] |= P.IsDown();
            Recovered[Team] |= Down[Team] && !P.IsDown() && P.Health == 1;
            const FAutomaton* Vehicle = nullptr;
            for (int I = 0; I < Match.Fleet().Count(); ++I)
            {
                const auto& Unit = Match.Fleet().Unit(I);
                if (Unit.RescueSlot >= 0 && Unit.Passenger == 2 * Team) { Vehicle = &Unit; break; }
            }
            Trace << (Team == 0 ? "aqua" : "coral") << ' ' << Step << ' ' << P.Health << ' ' << P.bTransported << ' '
                  << P.RescueTransfer << ' ' << P.Position.X << ' ' << P.Position.Y << ' ' << P.DownAge;
            if (Vehicle)
            {
                const auto& Mission = Match.Fleet().Rescue(Vehicle->RescueSlot);
                Phases[Team] |= 1u << static_cast<unsigned>(Mission.Phase);
                if (Optics && (Mission.Phase == ERescuePhase::Pickup || Mission.Phase == ERescuePhase::Delivery))
                {
                    const auto Axis = Mission.ScanAxis(P);
                    const auto Target = Mission.ScanTarget(P);
                    Trace << ' ' << Mission.ScanProgress() << ' ' << Target.X << ' ' << Target.Y << ' ' << Axis.X << ' ' << Axis.Y;
                }
                Trace << ' ' << static_cast<int>(Mission.Phase) << ' ' << Vehicle->Gate << ' ' << Mission.ExitGate
                      << ' ' << Vehicle->Position.X << ' ' << Vehicle->Position.Y << ' ' << Vehicle->Heading.X << ' ' << Vehicle->Heading.Y;
            }
            else { Trace << " -1"; Exited[Team] |= Recovered[Team]; }
            Trace << '\n';
        }
    }
    return Trace && Phases[0] == 127 && Phases[1] == 127 && Exited[0] && Exited[1] ? 0 : 1;
}
