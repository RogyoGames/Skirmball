#include "SportMatch.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

int WriteActionTrace(const char *Cases, const char *Output)
{
    using namespace Skirmball;
    std::ifstream Scenarios(Cases);
    std::ofstream Trace(Output);
    if (!Scenarios || !Trace)
    {
        return 2;
    }
    Trace << std::setprecision(9);
    std::string Line;
    while (std::getline(Scenarios, Line))
    {
        if (Line.empty() || Line.front() == '#')
        {
            continue;
        }
        std::istringstream Row(Line);
        std::string Name;
        int Steps, Kits[2], Held[2], From[2], To[2], Focus[2];
        FPoint Starts[4], Move[2];
        Row >> Name >> Steps >> Kits[0] >> Kits[1];
        for (auto &V : Starts)
        {
            Row >> V.X >> V.Y;
        }
        for (auto &V : Move)
        {
            Row >> V.X >> V.Y;
        }
        for (int I = 0; I < 2; ++I)
        {
            Row >> Held[I] >> From[I] >> To[I];
        }
        if (!(Row >> Focus[0] >> Focus[1]))
        {
            return 2;
        }
        FSportMatch Match(2);
        FMatchPreparation Setup;
        for (int I = 0; I < 2; ++I)
        {
            Setup.Kits[I][0].ReplaceStarting(static_cast<ECapacity>(Kits[I]));
        }
        Match.ApplyPreparation(Setup);
        for (int I = 0; I < 4; ++I)
        {
            Match.Transport(I, Starts[I], false);
        }
        for (int Step = 0; Step < Steps; ++Step)
        {
            std::array<FSeatCommand, FSportMatch::MaxPlayers> Input{};
            for (int I = 0; I < 2; ++I)
            {
                auto &Command = Input[I * 2];
                Command.Move = Move[I];
                const bool On = Step >= From[I] && Step < To[I];
                if (On)
                {
                    Command.Held = Held[I];
                    Command.Focus = Focus[I] * 255;
                }
                if (Step == From[I] && On)
                {
                    Command.Pressed = Command.Held;
                    Command.FocusPressed = Command.Focus > 165;
                }
                if (Step == To[I])
                {
                    Command.Released = Held[I];
                }
            }
            Match.StepLocal(Input, 15);
            Trace << Name << ' ' << Step << ' ' << Match.Ball().Carrier << ' ' << Match.NumShots() << ' '
                  << Match.NumEmitters();
            for (int I = 0; I < 4; ++I)
            {
                const auto &P = Match.Player(I);
                Trace << ' ' << P.Position.X << ' ' << P.Position.Y << ' ' << P.Health << ' ' << P.Sight.X << ' '
                      << P.Sight.Y << ' ' << P.DashTravel << ' ' << (P.DashSeconds > 0) << ' ' << P.bGuard << ' '
                      << P.Personal.Shield() << ' ' << P.Personal.Reflector();
            }
            std::vector<std::array<float, 5>> Shots;
            for (int I = 0; I < Match.NumShots(); ++I)
            {
                const auto &S = Match.Projectile(I);
                Shots.push_back({S.Position.X, S.Position.Y, static_cast<float>(S.Style), S.Velocity.X, S.Velocity.Y});
            }
            std::sort(Shots.begin(), Shots.end());
            for (const auto &S : Shots)
            {
                Trace << ' ' << S[2] << ' ' << S[0] << ' ' << S[1] << ' ' << S[3] << ' ' << S[4];
            }
            for (int I = 0; I < Match.NumEmitters(); ++I)
            {
                const auto &E = Match.Emitter(I);
                Trace << ' ' << E.Owner << ' ' << E.bMobile << ' ' << E.bOffensive << ' ' << E.Position.X << ' '
                      << E.Position.Y << ' ' << E.Heading.X << ' ' << E.Heading.Y;
            }
            Trace << '\n';
        }
    }
    return Trace ? 0 : 2;
}
