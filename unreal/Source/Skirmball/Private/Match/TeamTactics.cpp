#include "SportMatch.h"
#include "MatchMath.h"
#include "SportCourt.h"
#include <limits>

namespace Skirmball
{
namespace
{
struct FTeamProfile
{
    float Interval, Lead, FireWindow, Pressure, Recovery;
};
FTeamProfile Profile(EAiLevel Level)
{
    if (Level == EAiLevel::Low)
    {
        return {.44f, 0, .24f, 2.8f, .8f};
    }
    if (Level == EAiLevel::High)
    {
        return {.08f, .24f, .86f, 6.4f, .22f};
    }
    return {.12f, .09f, .58f, 4.8f, .4f};
}
} // namespace
int FSportMatch::ClosestEnemy(int Team, FPoint Position, float Range, FPoint &Point) const
{
    int Id = -1;
    float Best = Range * Range;
    auto Consider = [&](int Candidate, FPoint At) {
        const float Dist = (Position - At).LengthSquared();
        if (Dist < Best)
        {
            Best = Dist;
            Id = Candidate;
            Point = At;
        }
    };
    for (int I = 0; I < PlayerCount; ++I)
    {
        const auto &P = Players[I];
        if (!P.IsDown() && !P.bInLocker && P.Team != Team)
        {
            Consider(I, P.Position);
        }
    }
    for (int I = 0; I < Robots.Count(); ++I)
    {
        const auto &R = Robots.Unit(I);
        if (R.Health && !R.bWaitingForGate && !R.IsService())
        {
            Consider(R.Id, R.Position);
        }
    }
    return Id;
}
void FSportMatch::ReviewRoles(int Team)
{
    TacticsView().ReviewRoles(Team, TeamLevels[Team], Roles[Team], RuleSeconds);
}

void FTeamTacticsView::ReviewRoles(int Team, EAiLevel Level, FTeamRoles& Role, float StepSeconds) const
{
    if (Level == EAiLevel::Inactive)
    {
        return;
    }
    Role.NextReview -= StepSeconds;
    if (Role.NextReview > 0)
    {
        return;
    }
    Role.NextReview = Profile(Level).Interval;
    auto Closest = [&](FPoint Point, int Excluded) {
        int Seat = -1;
        float Best = std::numeric_limits<float>::max();
        for (int I = TeamStart(Team); I < TeamStart(Team) + TeamCount(Team); ++I)
        {
            const auto &P = Players[I];
            const float Dist = (P.Position - Point).LengthSquared();
            if (!P.IsDown() && !P.bInLocker && I != Excluded && Dist < Best)
            {
                Best = Dist;
                Seat = I;
            }
        }
        return Seat;
    };
    Role.Presser = MatchBall.PickupTeam >= 0 && MatchBall.PickupTeam != Team ? -1 : Closest(MatchBall.Position, -1);
    Role.Keeper = Closest({(Team == 0 ? -1.f : 1.f)*FSportCourt::GoalLine(), 0}, Role.Presser);
}

FSeatCommand FSportMatch::BotCommand(int Seat)
{
    const auto& P = Players[Seat];
    FPoint Threat;
    const bool Found = ClosestEnemy(P.Team, P.Position, 12.f, Threat) >= 0;
    return TacticsView().ChooseCommand(Seat, TeamLevels[P.Team], Roles[P.Team], Decisions[Seat],
                                       P.Kit.Active(), Found ? &Threat : nullptr);
}

FSeatCommand FTeamTacticsView::ChooseCommand(int Seat, EAiLevel Level, const FTeamRoles& Role,
    FBotDecision& Decision, ECapacity Kit, const FPoint* Threat) const
{
    const auto &P = Players[Seat];
    const int Team = P.Team, Number = Seat - TeamStart(Team), Carrier = MatchBall.Carrier;
    const auto Rules = Profile(Level);
    FSeatCommand Cmd;
    if (Level == EAiLevel::Inactive || P.IsDown())
    {
        Decision.PreviousHeld = 0;
        return Cmd;
    }
    if (P.bInLocker)
    {
        Cmd.Move = FLockerRoom(TeamCount(Team), Team).ExitDirection(P.Position);
        Decision.PreviousHeld = 0;
        return Cmd;
    }
    const float Sign = Team == 0 ? 1.f : -1.f;
    if (P.Health == 1 && P.Position.X * Sign < -FSportCourt::GoalLine())
    {
        Cmd.Move = UnitDirection(FSportCourt::NearestHomeStation(P.Position, Team) - P.Position, P.Facing);
        Decision.PreviousHeld = 0;
        return Cmd;
    }
    const FPoint Goal{Sign * FSportCourt::GoalLine(), 0};
    float Near = std::numeric_limits<float>::max();
    int Opponent = -1;
    for (int I = 0; I < PlayerCount; ++I)
    {
        const auto &Other = Players[I];
        const float D = (Other.Position - P.Position).LengthSquared();
        if (Other.Team != Team && !Other.IsDown() && !Other.bInLocker && D < Near)
        {
            Near = D;
            Opponent = I;
        }
    }
    const float Danger = Opponent < 0 ? 100.f : std::sqrt(Near);
    const bool See = Threat && !FSportCourt::Blocked(P.Position, *Threat);
    Cmd.Aim = See             ? UnitDirection(*Threat - P.Position, P.Facing)
              : Opponent >= 0 ? UnitDirection(Players[Opponent].Position - P.Position, P.Facing)
                              : P.Facing;
    FPoint Destination = Goal;
    bool Guard = false, DashNow = false;
    if (Carrier == Seat)
    {
        const float Zone = std::sqrt((Goal - P.Position).LengthSquared());
        if (Opponent >= 0 && Danger < 6 && (Players[Opponent].Position.X - P.Position.X) * Sign > 0 && Zone > 11)
        {
            Destination = P.Position + FPoint{4 * Sign, Players[Opponent].Position.Y >= P.Position.Y ? -3.4f : 3.4f};
            DashNow = Level != EAiLevel::Low && Danger < 4 && !(Decision.PreviousHeld & Dash);
        }
        const int Mate = SelectReceiver(Seat, -1, 0);
        if (!Decision.Choice && SimulationSeconds >= Decision.Deadline)
        {
            if (Zone < 18.5f && !FSportCourt::Blocked(P.Position, Goal))
            {
                const float Corner = FSportCourt::GoalHalfWidth() - .6f;
                float Y = MatchMath::Sin(Seat * 2.7f + SimulationSeconds * .75f) * Corner;
                if (Level == EAiLevel::High)
                {
                    float Best = 64.f;
                    for (int I = 0; I < PlayerCount; ++I)
                    {
                        const auto &Q = Players[I];
                        const float D = (Q.Position - Goal).LengthSquared();
                        if (Q.Team != Team && !Q.IsDown() && !Q.bInLocker && D < Best)
                        {
                            Best = D;
                            Y = Q.Position.Y >= 0 ? -Corner : Corner;
                        }
                    }
                }
                Decision.Choice = Shot;
                Decision.ShotTarget = Goal + FPoint{0, Y};
                Decision.Deadline = SimulationSeconds + .32f + std::min(.32f, Zone * .015f);
            }
            else if (Mate >= 0)
            {
                const FPoint To = Players[Mate].Position, Path = To - P.Position;
                bool ClearLane = !FSportCourt::Blocked(P.Position, To);
                for (int I = 0; ClearLane && I < PlayerCount; ++I)
                {
                    const auto &Q = Players[I];
                    if (Q.Team == Team || Q.IsDown() || Q.bInLocker)
                    {
                        continue;
                    }
                    const float T = std::clamp(
                        (Q.Position - P.Position).Dot(Path) / std::max(.000001f, Path.LengthSquared()), 0.f, 1.f);
                    ClearLane = (Q.Position - (P.Position + Path * T)).LengthSquared() >= 1.6f;
                }
                if (ClearLane && (Danger < Rules.Pressure || Path.X * Sign > 2.2f))
                {
                    Decision.Choice = Pass;
                    Decision.Deadline = SimulationSeconds + .27f;
                }
            }
        }
        if (Decision.Choice == Shot)
        {
            Destination = Decision.ShotTarget;
        }
    }
    else
    {
        Decision.Choice = 0;
        if (Carrier < 0 && Seat == Role.Presser)
        {
            Destination = MatchBall.Position + MatchBall.Velocity * Rules.Lead;
        }
        else if (Carrier >= 0 && Players[Carrier].Team != Team && Seat == Role.Presser)
        {
            Destination =
                Players[Carrier].Position + Players[Carrier].Velocity * (Level == EAiLevel::High ? .22f : 0.f);
            Guard = Danger < 6;
            DashNow = Level != EAiLevel::Low && Danger > 2.65f && Danger < 3.9f && !(Decision.PreviousHeld & Dash);
        }
        else if (Carrier >= 0 && Players[Carrier].Team != Team && Seat == Role.Keeper)
        {
            Destination = (Goal * -1.f).InterpolateTo(Players[Carrier].Position, .12f);
            Guard = true;
        }
        else if (Carrier >= 0 && Players[Carrier].Team == Team)
        {
            const auto Owner = Players[Carrier].Position;
            const float Lane =
                (Owner.Y >= 0 ? -1.f : 1.f) * (Number % 2 == 0 ? 6.7f : 5.2f) * (Number >= 2 ? -1.f : 1.f);
            Destination = {std::clamp(Owner.X + Sign * (Number >= 2 ? -5.f : 6.f), -30.f, 30.f), Owner.Y * .4f + Lane};
        }
        else
        {
            const auto Mark = Players[TeamStart(1 - Team) + (Number % TeamCount(1 - Team))].Position;
            Destination = Carrier < 0 ? FPoint{MatchBall.Position.X - Sign * (Seat == Role.Keeper ? 9.f : 3.5f),
                                               (Number % 2 == 0 ? 1.f : -1.f) * (4 + Number)}
                                      : Mark.InterpolateTo(Goal * -1.f, .25f);
            Guard = Carrier >= 0;
        }
    }
    const float WaitingRadius = FSportCourt::RestartRadius() + 1.f;
    float Contact;
    if ((Delivering || (MatchBall.PickupTeam >= 0 && MatchBall.PickupTeam != Team)) &&
        FirstContact(P.Position, Destination, {}, {}, WaitingRadius, Contact))
    {
        Destination = UnitDirection(P.Position, {-Sign,0}) * WaitingRadius;
        DashNow = false;
    }
    Cmd.Move = FSportCourt::SteerAroundCover(P.Position, Destination);
    const float Arc = FSportCourt::AreaRadius() + 1.4f;
    if (Carrier == Seat && Decision.Choice == Shot && (P.Position-Goal).LengthSquared() < Arc*Arc)
    {
        Cmd.Move = Cmd.Move * .18f;
        DashNow = false;
    }
    const auto Action = Decision.Choice;
    const bool Hold = SimulationSeconds < Decision.Deadline;
    if (Action && !Hold)
    {
        Decision.Choice = 0;
        Decision.Deadline = SimulationSeconds + Rules.Recovery;
    }
    const bool Gun =
        Kit == ECapacity::Rifle || Kit == ECapacity::Pistol || Kit == ECapacity::Grenade || Kit == ECapacity::Sniper;
    if (See && Gun && !Guard && Action != Shot && std::fmod(SimulationSeconds + Seat * .27f, 1.46f) < Rules.FireWindow)
    {
        Cmd.Held |= EAction::Fire;
        Cmd.Focus = 153;
    }
    if (Hold)
    {
        Cmd.Held |= Action;
    }
    if (Guard)
    {
        Cmd.Held |= Through;
    }
    if (DashNow)
    {
        Cmd.Held |= Dash;
    }
    Cmd.Pressed = Cmd.Held & ~Decision.PreviousHeld;
    Cmd.Released = Decision.PreviousHeld & ~Cmd.Held;
    Decision.PreviousHeld = Cmd.Held;
    return Cmd;
}
} // namespace Skirmball
