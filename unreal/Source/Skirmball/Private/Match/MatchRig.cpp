#include "MatchRig.h"
#include "ChallengerGeometryProgram.h"
#include "RefereeTiming.h"
#include "SportMatch.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace Skirmball
{
FMatchRig::FMatchRig() = default;
FMatchRig::~FMatchRig() = default;

void FMatchRig::BeginRound(int PlayerCount)
{
    if (!Runtime)
    {
        TArray<uint8> Program;
        if (!FFileHelper::LoadFileToArray(Program, *(FPaths::ProjectContentDir() / TEXT("StadiumRules/ChallengerGeometry.js"))))
        {
            UE_LOG(LogTemp, Fatal, TEXT("Missing packaged Challenger geometry"));
        }
        Program.Add(0);
#if PLATFORM_LINUX && UE_SERVER && (!UE_BUILD_SHIPPING || SKIRMBALL_PREFER_V8)
        bool UseV8 = SKIRMBALL_PREFER_V8 != 0;
#if !UE_BUILD_SHIPPING
        if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballV8Rig"))) { UseV8 = true; }
        if (FParse::Param(FCommandLine::Get(), TEXT("SkirmballQuickJsRig"))) { UseV8 = false; }
#endif
        if (UseV8)
        {
            Runtime = CreateV8GeometryProgram(Program);
        }
        else
#endif
        {
            Runtime = CreateQuickGeometryProgram(Program);
        }
    }
    Pending.fill(false);
    Runtime->BeginRound(PlayerCount);
}

void FMatchRig::CompleteStep(FSportMatch& Match)
{
#if UE_SERVER && !UE_BUILD_SHIPPING
    const FRefereeWorkScope Scope(Timing, false);
#endif
    for (int Seat = 0; Seat < Match.NumPlayers(); ++Seat)
    {
        float Inputs[32]{};
        Match.WriteChallengerDrawing(Seat, FChallengerPose::Read(Match.Player(Seat)), Match.ElapsedSeconds(), Inputs);
        std::copy_n(Inputs, 32, Runtime->Channels(Seat));
        Runtime->Advance(Seat);
        Pending[Seat] = true;
    }
}

void FMatchRig::ResolveSockets(FSportMatch& Match, int Seat)
{
#if UE_SERVER && !UE_BUILD_SHIPPING
    const FRefereeWorkScope Scope(Timing, true);
#endif
    if (!Pending[Seat]) { return; }
    Runtime->Resolve(Seat);
    const float* Frame = Runtime->Channels(Seat);
    if (Frame[39] != Frame[0]) { UE_LOG(LogTemp, Fatal, TEXT("Incomplete Challenger pose for seat %d"), Seat); }
    Match.CompleteChallengerPose(Seat, {{Frame[32], Frame[33]}, {Frame[34], Frame[35]},
                                {Frame[36], Frame[37]}, Frame[0], static_cast<int>(Frame[40])});
    Pending[Seat] = false;
}
}
