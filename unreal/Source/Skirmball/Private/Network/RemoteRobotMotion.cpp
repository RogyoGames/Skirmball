#include "RemoteRobotMotion.h"
#include "../Match/SportCourt.h"

FVector2D Skirmball::RemoteRobotMotion::Observe(const FMatchFrame& Earlier, int PreviousIndex, const FMatchFrame& Latest, int Index)
{
    if (!Earlier.RobotViews.IsValidIndex(PreviousIndex) || !Latest.RobotViews.IsValidIndex(Index) ||
        Earlier.Tick >= Latest.Tick || Latest.Tick - Earlier.Tick > 8 || Earlier.LastGoal != Latest.LastGoal ||
        Earlier.bFinished || Latest.bFinished) { return FVector2D::ZeroVector; }
    const auto& Before = Earlier.RobotViews[PreviousIndex];
    const auto& After = Latest.RobotViews[Index];
    // Gate crossings, rescue work, stops and attack transitions retain their confirmed choreography.
    if (Before.Id != After.Id || Before.Role != After.Role || Before.Pose != After.Pose || (After.Pose & 13) ||
        Before.RescuePhase || After.RescuePhase || FMath::Abs(int16(After.ActionTick - Before.ActionTick)) > 1)
    {
        return FVector2D::ZeroVector;
    }
    const FVector2D Ground = FVector2D(Latest.Robots[Index]) * .01;
    const FVector2D Step = (Ground - FVector2D(Earlier.Robots[PreviousIndex]) * .01) / double(Latest.Tick - Earlier.Tick);
    if (Step.IsNearlyZero() || Step.SizeSquared() > FMath::Square(.15)) { return FVector2D::ZeroVector; }
    // Constant deceleration to rest. At most 22 cm can separate a draw from the latest received position.
    const FVector2D Offset = (Step * (HorizonTicks * .5)).GetClampedToMaxSize(.22);
    const FPoint Start{float(Ground.X), float(Ground.Y)};
    const FPoint End{float(Ground.X + Offset.X), float(Ground.Y + Offset.Y)};
    const FPoint Legal = FSportCourt::OutsideCamps(FSportCourt::Constrain(End, .57f), .85f, false);
    if ((Legal-End).LengthSquared() > .0001f || FSportCourt::Blocked(Start, End, .57f)) { return FVector2D::ZeroVector; }
    return Offset;
}
