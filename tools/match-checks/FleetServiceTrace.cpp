#include "SportMatch.h"
#include <fstream>
#include <iomanip>

// The fleet and referee run normally. Short-lived rounds at the first sixteen combat hulls generate the service backlog.
int WriteFleetServiceTrace(const char* File)
{
    using namespace Skirmball;
    std::ofstream Out(File);
    FSportMatch Match(2);
    FMatchPreparation Setup;
    Setup.Levels.fill(EAiLevel::Inactive);
    Setup.Fleet.Select(EFleetMode::Reinforced);
    Match.ApplyPreparation(Setup);
    bool Boosted = false, Wiped = false, Returned = false;
    int Targeted = 0, LastTarget = -1;
    Out << std::setprecision(9);
    for (int Step = 0; Step < 21600; ++Step)
    {
        const auto& Fleet = Match.Fleet();
        for (int I = 0; I < Fleet.Count(); ++I)
        {
            const auto& Robot = Fleet.Unit(I);
            if (Robot.IsService() || !Robot.Health || Robot.bInCorridor || Robot.FieldAge() < 1.7f ||
                (Targeted >= 16 && Robot.Id != LastTarget)) { continue; }
            if (Robot.Id != LastTarget) { ++Targeted; LastTarget = Robot.Id; }
            for (int Shot = 0; Shot < 25; ++Shot) { Match.Fire(Robot.Position, {.12f, 0}, 0, .04f, 0, .19f); }
            break;
        }
        Match.StepLocal({}, 15);
        const FAutomaton* Cleaner = nullptr;
        for (int I = 0; I < Fleet.Count(); ++I)
        {
            if (Fleet.Unit(I).Role == EFleetRole::Cleaner) { Cleaner = &Fleet.Unit(I); break; }
        }
        Out << "service " << Step << ' ' << Fleet.DirtCount() << ' ' << (Cleaner ? Cleaner->Id : -1);
        if (Cleaner)
        {
            Out << ' ' << Cleaner->Gate << ' ' << Cleaner->bWiping << ' ' << Cleaner->ServiceBoost
                << ' ' << Cleaner->Position.X << ' ' << Cleaner->Position.Y;
            Wiped |= Cleaner->bWiping;
            Boosted |= Cleaner->ServiceBoost >= 1.f;
        }
        for (int I = 0; I < Fleet.DirtCount(); ++I)
        {
            const auto& Mark = Fleet.Dirt(I);
            Out << ' ' << int(Mark.Role) << ' ' << Mark.Style.Stamp << ' ' << Mark.Style.Size.X << ' ' << Mark.Style.Size.Y
                << ' ' << Mark.Position.X << ' ' << Mark.Position.Y << ' ' << Mark.Cleaning;
        }
        Out << '\n';
        if (Wiped && !Cleaner && Fleet.DirtCount() == 0) { Returned = true; break; }
    }
    return Out && Boosted && Returned ? 0 : 1;
}
