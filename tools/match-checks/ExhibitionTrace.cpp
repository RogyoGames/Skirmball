#include "SportMatch.h"
#include "RulePoseReplay.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>

int WriteExhibitionTrace(int Steps, const char* Output, int FirstShotStep, const FRulePoseStep& AfterStep)
{
    using namespace Skirmball;
    std::ofstream Trace(Output);
    if (!Trace || Steps<=0) { return 2; }
    Trace << std::setprecision(9);
    std::ofstream Wrecks;
    if (FirstShotStep >= 0) { Wrecks.open(std::string(Output) + ".wrecks"); Wrecks << std::setprecision(9); }
    FSportMatch Match(4);
    Match.ApplyPreparation(FMatchPreparation{});
    for (int S=0; S<Steps && !Match.IsFinished(); ++S)
    {
        Match.StepLocal({},0);
        if (AfterStep) { AfterStep(Match, S); }
        if (FirstShotStep >= 0)
        {
            if (S < FirstShotStep) { continue; }
            for (int I = 0; I < Match.Fleet().DirtCount(); ++I)
            {
                const auto& Mark = Match.Fleet().Dirt(I);
                Wrecks << S << ' ' << int(Mark.Style.Stamp) << ' ' << int(Mark.Role) << ' ' << Mark.Created << ' '
                       << Mark.Position.X << ' ' << Mark.Position.Y << ' ' << Mark.Impact.X << ' ' << Mark.Impact.Y << ' ' << Mark.Cleaning << '\n';
            }
            for (int I = 0; I < Match.NumShots(); ++I)
            {
                const auto& Shot = Match.Projectile(I);
                Trace << S << ' ' << I << ' ' << Shot.Team << ' ' << int(Shot.Style) << ' ' << Shot.CreditedSeat
                      << ' ' << Shot.Age << ' ' << Shot.Life << ' ' << Shot.StopAge << ' ' << Shot.Position.X << ' '
                      << Shot.Position.Y << ' ' << Shot.Velocity.X << ' ' << Shot.Velocity.Y << '\n';
            }
            continue;
        }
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
    if (FirstShotStep >= 0) { return Trace ? 0 : 2; }
    Trace << "result " << Match.IsFinished() << ' ' << Match.Score(0) << ' ' << Match.Score(1) << '\n';
    return Trace ? 0 : 2;
}
