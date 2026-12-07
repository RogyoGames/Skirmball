#include "SportMatch.h"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

int WriteMovementTrace(const char* InputFile, const char* OutputFile)
{
    std::ifstream Input(InputFile);
    std::ofstream Output(OutputFile);
    if (!Input || !Output) { return 1; }
    Output << std::setprecision(9);
    std::string Line, Last;
    int Tick = 0;
    uint8_t Held = 0;
    Skirmball::FChallenger Player;
    while (std::getline(Input,Line))
    {
        if (Line.empty() || Line.front()=='#') { continue; }
        std::istringstream Row(Line);
        std::string Name;
        float X,Y;
        int Steps,MX,MY,AX,AY,Focus,Dash,Cover,Fire;
        if (!(Row>>Name>>X>>Y>>Steps>>MX>>MY>>AX>>AY>>Focus>>Dash>>Cover>>Fire)) { return 1; }
        if (Last!=Name) { Last=Name; Tick=0; Held=0; Player={}; Player.Position={X,Y}; }
        Skirmball::FSeatCommand Cmd;
        Cmd.Move={MX/127.f,MY/127.f}; Cmd.Aim={AX/127.f,AY/127.f}; Cmd.Focus=static_cast<uint8_t>(Focus);
        Cmd.Held=(Dash?Skirmball::Dash:0)|(Cover?Skirmball::Shot:0)|(Fire?Skirmball::Fire:0);
        for (int I=0; I<Steps; ++I)
        {
            Cmd.Pressed=Cmd.Held & ~Held; Cmd.Released=Held & ~Cmd.Held; Held=Cmd.Held;
            Skirmball::FSportMatch::AdvanceMovement(Player,Cmd);
            const auto& P=Player;
            Output<<Name<<' '<<++Tick;
            for (float V : {P.HalfPose.Position.X,P.HalfPose.Position.Y,P.Position.X,P.Position.Y,
                P.Velocity.X,P.Velocity.Y,P.Facing.X,P.Facing.Y,P.Sight.X,P.Sight.Y,P.DashTravel,
                float(P.DashSeconds>0),float(P.Cover>=0),float(P.bPeeking),Cmd.Move.X,Cmd.Move.Y})
                { Output<<' '<<V; }
            float HalfChannels[32] {}, FullChannels[32] {};
            P.HalfPose.Write(HalfChannels);
            Skirmball::FChallengerPose::Read(P).Write(FullChannels);
            for (const float* Frame : {HalfChannels,FullChannels})
            {
                for (int Channel : {1,2,3,4,5,6,7,8,11,12,14,20,28}) { Output<<' '<<Frame[Channel]; }
            }
            Output<<'\n';
        }
    }
    return Output.good() ? 0 : 1;
}
