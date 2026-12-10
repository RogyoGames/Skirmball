#include "SportMatch.h"
#include <fstream>
#include <iomanip>

int WriteLockerTrace(const char* InputsPath, const char* Output)
{
    using namespace Skirmball;
    std::ifstream Recorded(InputsPath);
    std::ofstream Trace(Output);
    Trace << std::setprecision(9);
    bool Complete = true;
    for (int Size : {2, 4})
    {
        FSportMatch Match(Size);
        FMatchPreparation Setup;
        Setup.Levels.fill(EAiLevel::Inactive);
        bool Entered[2]{}, Exited[2]{};
        for (int Team = 0; Team < 2; ++Team)
        {
            Setup.Kits[Team][0].RemoveStartingSlot();
            Match.Transport(Team * Size, Match.Room(Team).ToWorld({0, -1}), false);
        }
        Match.ApplyPreparation(Setup);
        for (int Step = 0; Step < 3800; ++Step)
        {
            std::array<FSeatCommand, FSportMatch::MaxPlayers> Inputs{};
            for (int Team = 0; Team < 2; ++Team)
            {
                auto& Command = Inputs[Team * Size];
                int RecordedSize, RecordedTeam, RecordedStep;
                if (!(Recorded >> RecordedSize >> RecordedTeam >> RecordedStep >> Command.Move.X >> Command.Move.Y) ||
                    RecordedSize != Size || RecordedTeam != Team || RecordedStep != Step) { return 2; }
                if (Step >= 290 && Step < 320) { Command.Held = Shot; }
                if (Step == 290) { Command.Pressed = Shot; }
                if (Step == 320) { Command.Released = Shot; }
            }
            Match.StepLocal(Inputs, 255);
            for (int Team = 0; Team < 2; ++Team)
            {
                const auto& P = Match.Player(Team * Size);
                const auto& Room = Match.Room(Team);
                Entered[Team] |= P.bInLocker;
                Exited[Team] |= Entered[Team] && !P.bInLocker;
                Trace << "locker" << Size << Team << ' ' << Step << ' ' << P.bInLocker << ' ' << Match.DoorOpen(4 + Team)
                      << ' ' << static_cast<int>(Room.SoldMask()) << ' ' << static_cast<int>(Room.Offer(0))
                      << ' ' << P.Kit.Credits() << ' ' << static_cast<int>(P.Kit.Active())
                      << ' ' << P.Position.X << ' ' << P.Position.Y << ' ' << P.Facing.X << ' ' << P.Facing.Y << '\n';
            }
        }
        for (int Team = 0; Team < 2; ++Team)
        {
            Complete &= Exited[Team] && Match.Player(Size * Team).Kit.Credits() == 0 && Match.Room(Team).SoldMask() == 0 && Match.Room(Team).StockCycle() == 1;
        }
    }
    return Trace && Complete ? 0 : 1;
}
