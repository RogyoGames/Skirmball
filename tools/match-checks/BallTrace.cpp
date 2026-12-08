#include "SportMatch.h"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

int WriteBallTrace(const char *Cases, const char *Output)
{
    using namespace Skirmball;
    std::ifstream Scenarios(Cases);
    std::ofstream Trace(Output);
    std::ofstream Drawings(std::string(Output) + ".poses");
    if (!Scenarios || !Trace || !Drawings)
    {
        return 2;
    }
    Drawings << std::setprecision(9);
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
        int Kind, Press, Release;
        FPoint Mate, Opponent, Move;
        if (!(Row >> Name >> Kind >> Press >> Release >> Mate.X >> Mate.Y >> Opponent.X >> Opponent.Y >> Move.X >>
              Move.Y))
        {
            return 2;
        }
        FSportMatch Match(2);
        Match.Transport(0, {}, false);
        Match.Transport(1, Mate, false);
        Match.Transport(2, Opponent, false);
        Match.Transport(3, {22, -9}, false);
        for (int Step = 0; Step < 190; ++Step)
        {
            std::array<FSeatCommand, FSportMatch::MaxPlayers> Inputs{};
            auto &Input = Inputs[0];
            const bool Held = Step >= Press && Step < Release;
            if (Held)
            {
                Input.Held = static_cast<uint8_t>(Kind);
            }
            if (Step == Press)
            {
                Input.Pressed = static_cast<uint8_t>(Kind);
            }
            if (Step == Release)
            {
                Input.Released = static_cast<uint8_t>(Kind);
            }
            if (Held && Step >= 19)
            {
                Input.Move = Move;
            }
            if (Name == "crossing-receiver" && Step < 85)
            {
                Inputs[1].Move = {0, 1};
            }
            Match.StepLocal(Inputs, 15);
            for (int Seat = 0; Seat < Match.NumPlayers(); ++Seat)
            {
                float Channels[32]{};
                Match.WriteChallengerDrawing(Seat, FChallengerPose::Read(Match.Player(Seat)), Match.ElapsedSeconds(),
                                             Channels);
                Drawings << Name << ' ' << Step << ' ' << Seat;
                for (float Channel : Channels)
                {
                    Drawings << ' ' << Channel;
                }
                Drawings << '\n';
            }
            const auto &B = Match.Ball();
            const auto &Player = Match.Player(0);
            const int Charge = B.Charge == Pass      ? 1
                               : B.Charge == Through ? 2
                               : B.Charge == Shot    ? 3
                               : B.Charge == Clear   ? 4
                                                     : 0;
            Trace << Name << ' ' << Step << ' ' << B.Carrier << ' ' << Charge << ' ' << (B.FlightSeconds > 0) << ' '
                  << B.Position.X << ' ' << B.Position.Y << ' ' << B.Height << ' ' << Player.bGather << ' '
                  << Player.GestureAge << ' ' << B.OrientationRadians << '\n';
        }
    }
    return Trace ? 0 : 2;
}
