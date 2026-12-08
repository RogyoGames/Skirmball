#include "SportMatch.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <vector>

int WriteExhibitionTrace(int Steps,const char* Output)
{
    using namespace Skirmball;
    std::ofstream Trace(Output);
    if (!Trace || Steps<=0) { return 2; }
    Trace << std::setprecision(9);
    FSportMatch Match(4);
    Match.ApplyPreparation(FMatchPreparation{});
    for (int S=0; S<Steps && !Match.IsFinished(); ++S)
    {
        Match.StepLocal({},0);
        const auto& Ball=Match.Ball();
        Trace << "match " << S << ' ' << Match.Score(0) << ' ' << Match.Score(1) << ' ' << Ball.Carrier << ' '
              << Ball.Position.X << ' ' << Ball.Position.Y << ' ' << Match.Fleet().Count() << ' ' << Match.NumShots() << '\n';
        for (int I=0; I<Match.NumPlayers(); ++I)
        {
            const auto& P=Match.Player(I);
            Trace << "player " << S << ' ' << I << ' ' << P.Health << ' ' << P.Position.X << ' ' << P.Position.Y << ' '
                  << P.Sight.X << ' ' << P.Sight.Y << ' ' << P.LastMove.X << ' ' << P.LastMove.Y << '\n';
        }
        std::vector<const FAutomaton*> Fleet;
        for (int I=0; I<Match.Fleet().Count(); ++I) { Fleet.push_back(&Match.Fleet().Unit(I)); }
        std::sort(Fleet.begin(),Fleet.end(),[](auto* A,auto* B){ return A->Id<B->Id; });
        for (const auto* U : Fleet)
        {
            Trace << "robot " << S << ' ' << U->Id << ' ' << static_cast<int>(U->Role) << ' ' << U->Health << ' '
                  << U->Position.X << ' ' << U->Position.Y << ' ' << U->Heading.X << ' ' << U->Heading.Y << ' ' << U->Age << '\n';
        }
    }
    return Trace ? 0 : 2;
}
