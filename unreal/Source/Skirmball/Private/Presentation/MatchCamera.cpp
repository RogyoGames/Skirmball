#include "MatchCamera.h"
#include "Engine/World.h"
#include "../Match/SportCourt.h"
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Misc/CommandLine.h"

namespace
{
FVector2D Vector(Skirmball::FPoint P) { return {P.X, P.Y}; }
Skirmball::FPoint Point(FVector2D V) { return {float(V.X), float(V.Y)}; }
FVector2D ScreenVector(FVector2D World) { return {World.X, -World.Y}; }

FVector2D ScreenOriginFor(const Skirmball::FBroadcastCell& Cell, FVector2D Focus, float Scale, double Height)
{
    return FVector2D(Cell.Centroid.X, 1. - Cell.Centroid.Y) * Height - ScreenVector(Focus) * Scale;
}

void IncludeRoute(FBox2D& Limits, FVector2D At, FVector2D Lead, bool Home)
{
    using Skirmball::FSportCourt;
    const FVector2D Ahead = Vector(FSportCourt::Clip(Point(At + Lead), .25f));
    const FVector2D Padding(1.5, 1.5);
    Limits += Ahead - Padding;
    Limits += Ahead + Padding;
    const FVector2D Goal(Home ? FSportCourt::GoalLine() : -FSportCourt::GoalLine(), 0);
    const auto ToGoal = Goal - At;
    const double Alignment = FVector2D::DotProduct(ToGoal.GetSafeNormal(), Lead.GetSafeNormal());
    const double Weight = FMath::Clamp((Alignment - .70) / .24, 0., 1.) *
                          FMath::Clamp((Lead.Size() + 2. - ToGoal.Size()) / 5., 0., 1.);
    const FVector2D Posts(1.65, FSportCourt::GoalHalfWidth() + 1.5);
    Limits += FMath::Lerp(Ahead - Padding, Goal - Posts, Weight);
    Limits += FMath::Lerp(Ahead + Padding, Goal + Posts, Weight);
}

FVector2D FitPreferredFocus(const Skirmball::FBroadcastCell& Cell, FVector2D Middle, FVector2D Extent,
                             FVector2D Preferred, float Zoom)
{
    const FVector2D Shift = Middle - Preferred;
    double Keep = 1.;
    for (int I = 0; I < Cell.Count; ++I)
    {
        const auto A = Cell.Corners[I], Edge = Cell.Corners[(I + 1) % Cell.Count] - A;
        FVector2D Normal(Edge.Y, -Edge.X);
        const double Clearance = FVector2D::DotProduct(Normal, Vector(A - Cell.Centroid));
        Normal *= FMath::Sign(Clearance);
        const double Travel = FVector2D::DotProduct(Normal, Shift);
        if (Travel > .00001)
        {
            const double Occupied = FMath::Abs(Normal.X) * Extent.X + FMath::Abs(Normal.Y) * Extent.Y;
            Keep = FMath::Min(Keep, FMath::Clamp((2. * Zoom * FMath::Abs(Clearance) - Occupied) / Travel, 0., 1.));
        }
    }
    return Middle - Shift * Keep;
}
}

void FMatchCamera::FrameRoom(int Team, FBox2D Shoppers, int TeamSize, float Seconds)
{
    auto& View = Indoor[Team];
    const auto& Cell = Partition.Room(Team);
    if (!Cell.Count) { View.bTracked = false; return; }
    if (Shoppers.bIsValid)
    {
        const Skirmball::FLockerRoom Layout(TeamSize, Team);
        const auto Middle = Shoppers.GetCenter();
        const auto Focus = FMath::Lerp(Middle, Vector(Layout.Centre()), .24);
        const auto Reach = FVector2D::Min(FVector2D(4.3, 3.8) + Shoppers.GetExtent(),
                                          FVector2D(Layout.Width(), Layout.Height()) * .5 + FVector2D(.55, .55));
        const double Blend = View.bTracked ? 1. - FMath::Exp(-8. * Seconds) : 1.;
        View.Focus = FMath::Lerp(View.Focus, Focus, Blend);
        View.Extent = FMath::Lerp(View.Extent, Reach + (Focus - Middle).GetAbs(), Blend);
        View.bTracked = true;
    }
    const float Zoom = Cell.Fit(Point(View.Extent), 4.5f, 20.f);
    View.Scale = ViewSize.Y / (2. * Zoom);
    View.Origin = ScreenOriginFor(Cell, View.Focus, View.Scale, ViewSize.Y);
}

void FMatchCamera::Update(UGameInstance* Game, const FMatchView& Display, FVector2D Screen, float Seconds)
{
    using namespace Skirmball;
    const auto& Frame = Display.From;
    if (!Game || Screen.X <= 0 || Screen.Y <= 0 || !Frame.Players.Num()) { return; }
    ViewSize = {Screen.X, Screen.Y * .85};
    const auto* Mode = Game->GetWorld()->GetAuthGameMode<AArenaGameMode>();
    const auto* Match = Mode ? &Mode->GetMatch() : nullptr;
    const bool Local = Match && Game->GetWorld()->GetNetMode() == NM_Standalone;
    const float Fraction = Local ? Mode->LocalPresentationFraction() : 1.f;
    const float Age = Local ? Match->GoalAge() - (1.f - Fraction) * FSportMatch::RuleSeconds : float((Display.Tick - Frame.LastGoal) / 60.);
    const float ToCenter = Frame.bWaitingForKickoff && !Frame.bFinished ? FMath::SmoothStep(0.f, 1.f, (Age - 1.f) / .95f) : 0.f;
    FVector2D Ball = (Local ? Vector(Match->SampleLocalBall(Fraction).Position) : Display.BallPosition()) * (1.f - ToCenter);
    if (!Frame.CampExitPhase) { bHasExit = false; }
    if (Frame.CampExitPhase == 2) { ExitPoint = FVector2D(Frame.CampExitAt) * .01; ExitTick = Frame.CampExitTick; bHasExit = true; }
    if (Frame.bWaitingForKickoff && !Frame.bFinished && Frame.RestartTeam < 0 && Frame.RestartStepsLeft <= 150)
    {
        const float ExitAge = Local ? Match->LocalSeconds() - Match->LastCampExit().Time : Display.Age(ExitTick);
        if ((Local && Match->LastCampExit().Time >= 0.f) || bHasExit)
        {
            Ball = (Local ? Vector(Match->LastCampExit().Position) : ExitPoint) * (1.f - FMath::SmoothStep(0.f, .4f, ExitAge));
        }
    }

    const AMatchController* Seats[FSportMatch::MaxPlayers]{};
    int Active = 0;
    for (const ULocalPlayer* LocalPlayer : Game->GetLocalPlayers())
    {
        const auto* Controller = Cast<AMatchController>(LocalPlayer->PlayerController);
        const int Seat = Controller ? Controller->GetSeat() : INDEX_NONE;
        if (Frame.Players.IsValidIndex(Seat) && Seat < FSportMatch::MaxPlayers) { Seats[Seat] = Controller; ++Active; }
    }
    FBox2D Field(Ball, Ball), Shoppers[2] {FBox2D(ForceInit), FBox2D(ForceInit)};
    FVector2D Positions[FSportMatch::MaxPlayers];
    int Outside = 0;
    for (int Seat = 0; Seat < Frame.Players.Num() && Seat < FSportMatch::MaxPlayers; ++Seat)
    {
        FChallengerPose Pose;
        float Time;
        if (Local && Mode->SampleLocalChallenger(Seat, Pose, Time)) { Positions[Seat] = Vector(Pose.Position); }
        else if (!Match && Seats[Seat] && Seats[Seat]->PredictLocalPose(Pose)) { Positions[Seat] = Vector(Pose.Position); }
        else { Positions[Seat] = Match ? Vector(Match->Player(Seat).Position) : Vector(Display.Player(Seat).Position); }
        if (Frame.Pose[Seat] & 4)
        {
            if (Seats[Seat]) { Shoppers[Seat < Frame.HomeSize ? 0 : 1] += Positions[Seat]; }
        }
        else { Field += Positions[Seat]; ++Outside; }
    }
    const bool WantsField = Outside > 0 || Active <= 1;
    const float Aspect = ViewSize.X / ViewSize.Y;
    Partition.Update(WantsField, Shoppers[0].bIsValid, Shoppers[1].bIsValid, Aspect, FSportCourt::Gate(4), Seconds);
    for (int Team = 0; Team < 2; ++Team)
    {
        Occupied[Team] = Partition.Room(Team).Count > 0;
        FrameRoom(Team, Shoppers[Team], Team ? Frame.Players.Num() - Frame.HomeSize : Frame.HomeSize, Seconds);
    }
    const auto& Cell = Partition.Field();
    bField = Cell.Count > 0;
    if (!bField || !WantsField)
    {
        bFramed = false; ExtraZoom = 0.f; LeadPan = FVector2D::ZeroVector;
        for (auto& Runner : Runners) { Runner = {}; }
        return;
    }
    bool Overview = FParse::Param(FCommandLine::Get(), TEXT("SkirmballOverview")) || (Mode && Mode->LocalPhase() == ELocalMatchPhase::Preparation);
#if !UE_BUILD_SHIPPING && !UE_SERVER
    // The approved diagnostic player shows the whole stadium for the first 3.5 seconds of its reviews.
    static const bool bReviewOpening = FParse::Param(FCommandLine::Get(), TEXT("SkirmballReviewOpening"))
        || FParse::Param(FCommandLine::Get(), TEXT("SkirmballCircleReview"));
    Overview |= bReviewOpening && Frame.Tick < 210;
#endif
    const FVector2D Margin(9., 6.), Minimum(6., 4.);
    auto DesiredMin = Field.Min - Margin, DesiredMax = Field.Max + Margin;
    if (Overview)
    {
        const FVector2D Court = FVector2D(FSportCourt::Width(), FSportCourt::Height()) * .505;
        DesiredMin = FVector2D::Min(DesiredMin, -Court);
        DesiredMax = FVector2D::Max(DesiredMax, Court);
    }
    const double Blend = bFramed ? 1. - FMath::Exp(-5. * Seconds) : 1.;
    FrameMin = FVector2D::Min(FMath::Lerp(FrameMin, DesiredMin, Blend), Field.Min - Minimum);
    FrameMax = FVector2D::Max(FMath::Lerp(FrameMax, DesiredMax, Blend), Field.Max + Minimum);
    bFramed = true;
    const FVector2D Focus = (FrameMin + FrameMax) * .5;
    float Zoom = Cell.Fit(Point((FrameMax - FrameMin) * .5), 8.f, MAX_flt);
    FVector2D Preferred = Focus;
    FBox2D Route(Field.Min - Minimum, Field.Max + Minimum);
    bool Anticipating = false;
    const float MotionSeconds = Mode && Mode->LocalPhase() != ELocalMatchPhase::Playing ? 0.f : Seconds;
    for (const ULocalPlayer* LocalPlayer : Game->GetLocalPlayers())
    {
        const int Slot = LocalPlayer->GetIndexInGameInstance();
        if (Slot < 0 || Slot >= UE_ARRAY_COUNT(Runners)) { continue; }
        const auto* Controller = Cast<AMatchController>(LocalPlayer->PlayerController);
        const int Seat = Controller ? Controller->GetSeat() : INDEX_NONE;
        if (Overview || !Frame.Status.IsValidIndex(Seat) || !Frame.Status[Seat] || (Frame.Pose[Seat] & 4) || (Frame.Gestures[Seat].Effects & 64))
        { Runners[Slot] = {}; continue; }
        const FVector2D Velocity = Local ? Vector(Match->Player(Seat).Velocity) : FVector2D(Frame.Velocities[Seat]) * .01;
        const FVector2D Stick = Local ? Vector(Match->Player(Seat).LastMove) : Controller->LocalMovementStick();
        const bool Interrupted = Local ? Match->Player(Seat).bAdvancedByDash || Match->Player(Seat).Recoil.Remaining > 0.f
                                       : (Frame.Pose[Seat] & 1) || (Frame.Gestures[Seat].Boundary && Display.Age(Frame.Gestures[Seat].RecoilTick) < .24f);
        const auto Lead = Runners[Slot].Advance(Seat, Stick, Velocity, Interrupted, MotionSeconds);
        if (Lead.SizeSquared() > .01) { IncludeRoute(Route, Positions[Seat], Lead, Seat < Frame.HomeSize); Anticipating = true; }
    }
    if (!Overview && (Anticipating || ExtraZoom >= .005f || LeadPan.SizeSquared() >= .0001))
    {
        const float Baseline = Zoom;
        Zoom = Cell.Fit(Point(Route.GetExtent()), Baseline + ExtraZoom * FMath::Exp(-1.9f * MotionSeconds), MAX_flt);
        Preferred = FitPreferredFocus(Cell, Route.GetCenter(), Route.GetExtent(), Focus + LeadPan * FMath::Exp(-3.8f * MotionSeconds), Zoom);
        LeadPan = Preferred - Focus;
        ExtraZoom = FMath::Max(0.f, Zoom - Baseline);
    }
    else { LeadPan = FVector2D::ZeroVector; ExtraZoom = 0.f; }
    PixelsPerMeter = ViewSize.Y / (2. * Zoom);
    ScreenOrigin = ScreenOriginFor(Cell, Preferred, PixelsPerMeter, ViewSize.Y);
    const auto LeftTop = ScreenToCourt({0, 0}), RightBottom = ScreenToCourt(ViewSize);
    const FVector2D Wake(3.5, 3.5);
    FieldBounds = FBox2D({LeftTop.X, RightBottom.Y}, {RightBottom.X, LeftTop.Y}).ExpandBy(Wake);
}

FVector2D FMatchCamera::ScreenToCourt(FVector2D Pixel) const
{
    return ScreenVector((Pixel - ScreenOrigin) / PixelsPerMeter);
}
