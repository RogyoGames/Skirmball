#include "GoalLightingReview.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "SportCourt.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
void SetAction(Skirmball::FSeatCommand& Command, uint8& Previous, uint8 Held)
{
    Command.Held = Held;
    Command.Pressed = Held & ~Previous;
    Command.Released = Previous & ~Held;
    Previous = Held;
}
}

bool FGoalLightingReview::Configure()
{
    if (!FParse::Value(FCommandLine::Get(), TEXT("SkirmballGoalSequence="), Directory) || Directory.IsEmpty())
    {
        return false;
    }
    Team = FParse::Param(FCommandLine::Get(), TEXT("SkirmballCoralGoal")) ? 1 : 0;
    return true;
}

void FGoalLightingReview::Drive(Skirmball::FSportMatch& Match,
    std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands)
{
    using namespace Skirmball;
    Commands = {};
    const int32 Passer = Match.TeamStart(Team);
    const int32 Finisher = Passer + 1;
    const float Towards = Team == 0 ? 1.f : -1.f;
    if (Match.LocalStepCount() == 0)
    {
        Match.Transport(Passer, {}, false);
        Match.Transport(Finisher, {Towards * 5.f, 0.f}, false);
    }
    const float Time = Match.ElapsedSeconds();
    SetAction(Commands[Passer], PreviousPass, Time >= 1.6f && Time < 2.1f ? EAction::Pass : 0);
    if (Match.Ball().Carrier == Finisher && Time < 4.f)
    {
        Match.Transport(Finisher, {Towards * (FSportCourt::GoalLine() - 12.f), 0.f}, false);
    }
    if (Time >= 4.f && Time < 4.72f) { Commands[Finisher].Move = {Towards, 0.f}; }
    SetAction(Commands[Finisher], PreviousShot, Time >= 4.f && Time < 4.65f ? EAction::Shot : 0);
}

void FGoalLightingReview::Capture(const Skirmball::FSportMatch& Match, bool bResultVisible)
{
    if (!IsActive() || FScreenshotRequest::IsScreenshotRequested()) { return; }
    constexpr float Ages[] = {.15f, .55f, 1.1f, 1.9f, 2.6f, 4.f};
    FString Name;
    if (NeutralFrame < 2 && Match.ElapsedSeconds() >= .4f + .7f * NeutralFrame)
    {
        Name = FString::Printf(TEXT("neutral-%d"), NeutralFrame++);
    }
    else if (GoalFrame < UE_ARRAY_COUNT(Ages) && Match.Scorer() == Team && Match.GoalAge() >= Ages[GoalFrame])
    {
        Name = FString::Printf(TEXT("goal-%d"), GoalFrame++);
    }
    if (!Name.IsEmpty())
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball goal sequence %s time=%.6f age=%.6f score=%d-%d impact=%.4f scorer=%d assist=%d finished=%d"),
            *Name, Match.ElapsedSeconds(), Match.GoalAge(), Match.Score(0), Match.Score(1),
            Match.GoalHeightOnCourt(), Match.GoalFinisher(), Match.GoalAssistant(), int(Match.IsFinished()));
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory, Name + TEXT(".png")), bResultVisible, false);
    }
}
#endif
