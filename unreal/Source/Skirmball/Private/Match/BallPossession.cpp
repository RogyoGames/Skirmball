#include "SportMatch.h"
#include "MatchMath.h"
#include "SportCourt.h"
#include <limits>

namespace Skirmball
{
namespace
{

float ThrowSpeed(uint8_t Kind, float Power)
{
    if (Kind == Pass)
    {
        return (350.f + 760.f * Power) * .045f;
    }
    if (Kind == Shot)
    {
        return (435.f + 1025.f * Power) * .045f;
    }
    if (Kind == Clear)
    {
        return 525.f * .045f;
    }
    return (310.f + 710.f * Power) * .045f;
}
} // namespace

void FSportMatch::TakeBall(int Seat, const FSeatCommand &Input, bool Ground)
{
    auto &Player = Players[Seat];
    auto &Ball = MatchBall;
    Player.Gesture = 0;
    Player.GestureTick = TickNumber;
    Player.bGather = Ground;
    Player.GestureAge = 0;
    Player.Contact = Ball.Position;
    Player.ContactYaw = -Ball.OrientationRadians;
    Player.Cover = -1;
    Player.bPeeking = Player.bGuard = false;
    Player.Exposure = 0;
    Player.Receiver = -1;
    Player.PreviousSelector = Input.Receiver;
    const int Passer = Ball.Passer;
    ReturnPropulsorSeats = 0;
    Ball = {};
    if (Passer >= 0 && Passer != Seat && Players[Passer].Team == Player.Team) { Ball.Assistant = Passer; }
    Ball.Position = Player.Contact;
    Ball.OrientationRadians = -Player.ContactYaw;
    Ball.Carrier = Seat;
    Ball.bBufferPass = (Input.Pressed & Pass) != 0;
    Ball.bRequireRelease = (Input.Held & (Shot | Through | Clear)) != 0;
}

int FSportMatch::SelectReceiver(int Carrier, int Current, int Change) const
{
    return TacticsView().SelectReceiver(Carrier, Current, Change);
}

int FTeamTacticsView::SelectReceiver(int Carrier, int Current, int Change) const
{
    const auto &P = Players[Carrier];
    const auto Eligible = [&](int I) {
        return I >= 0 && I < PlayerCount && I != Carrier && Players[I].Team == P.Team && !Players[I].IsDown() &&
               !Players[I].bInLocker && (Players[I].Position - P.Position).LengthSquared() <= 11.655f * 11.655f;
    };
    if (Eligible(Current))
    {
        if (!Change)
        {
            return Current;
        }
        const int Size = TeamCount(P.Team), Base = TeamStart(P.Team);
        for (int I = 1; I <= Size; ++I)
        {
            const int Next = Base + (Current - Base + Change * I + Size * 2) % Size;
            if (Eligible(Next))
            {
                return Next;
            }
        }
    }
    int Best = -1;
    float Rank = std::numeric_limits<float>::max();
    for (int I = 0; I < PlayerCount; ++I)
    {
        if (!Eligible(I))
        {
            continue;
        }
        const float Cost = (Players[I].Position - P.Position).LengthSquared() +
                           (FSportCourt::Blocked(P.Position, Players[I].Position) ? 100.f : 0.f);
        if (Cost < Rank)
        {
            Rank = Cost;
            Best = I;
        }
    }
    return Best;
}

void FSportMatch::ReleaseBall(int Carrier, uint8_t Kind)
{
    auto &Ball = MatchBall;
    auto &Player = Players[Carrier];
    const float Power = std::clamp(Ball.ChargeSeconds / FBall::FullChargeSeconds, 0.f, 1.f);
    if (Kind == Pass)
    {
        if (Player.Receiver < 0)
        {
            Ball.Charge = 0;
            return;
        }
        const auto &Mate = Players[Player.Receiver];
        const float Flight = std::sqrt((Mate.Position - Ball.Position).LengthSquared()) / ThrowSpeed(Pass, Power);
        Ball.Travel = FSportCourt::Clip(Mate.Position + (Mate.Velocity * Flight) * .86f, .5f) - Ball.Position;
    }
    else
    {
        const float Reach = Kind == Clear  ? 175.f + 305.f * Power
                            : Kind == Shot ? 240.f + 330.f * Power
                                           : 82.f + 244.f * Power;
        const FPoint Destination = Ball.Position + (Ball.Windup * Reach) * .045f;
        Ball.Travel = Destination - Ball.Position;
    }
    Player.ThrowDirection = UnitDirection(Ball.Travel, Player.Facing);
    Ball.ReleaseDelay = Kind == Shot ? .055f : Player.ThrowDirection.Dot(Player.Facing) > .38f ? 0.f : .18f;
    Player.GestureTick = TickNumber + static_cast<uint32_t>(std::round(Ball.ReleaseDelay * 60.f));
    Player.Gesture = Kind == Pass ? 1 : Kind == Through ? 2 : Kind == Shot ? 3 : 4;
    Player.bGather = false;
    Player.GestureAge = -Ball.ReleaseDelay;
    Player.GesturePower = Power;
    Ball.FlightKind = Kind;
    Ball.Charge = 0;
    if (Ball.ReleaseDelay <= 0)
    {
        LaunchBall(Carrier);
    }
}

void FSportMatch::LaunchBall(int Carrier)
{
    auto &Ball = MatchBall;
    const auto &Player = Players[Carrier];
    if (Player.ThrowDirection.Dot(Player.Facing) <= .38f)
    {
        Ball.Position = Ball.Position + Player.ThrowDirection * .32f;
    }
    const float Distance = std::sqrt(Ball.Travel.LengthSquared());
    const float Power = std::clamp(Ball.ChargeSeconds / FBall::FullChargeSeconds, 0.f, 1.f);
    const auto Kind = Ball.FlightKind;
    Ball.FlightDuration = std::max(.0167f, Distance / ThrowSpeed(Kind, Power));
    Ball.FlightSeconds = Ball.FlightDuration;
    Ball.FlightAge = Ball.Height = Ball.ReleaseDelay = 0;
    Ball.LaunchTick = TickNumber;
    Ball.FlightStart = Ball.Position;
    Ball.FlightEnd = Ball.Position + Ball.Travel;
    Ball.Velocity = Ball.Travel / Ball.FlightDuration;
    Ball.OrientationRadians = MatchMath::Atan2(Player.ThrowDirection.Y, Player.ThrowDirection.X);
    Ball.SpinRadiansPerSecond = Kind == Shot ? 4.5f : Kind == Through ? 2.8f : 1.9f;
    const float Factor = Kind == Through ? .063f : Kind == Pass ? .032f : .015f;
    const float Gravity = (Kind == Through ? 248.f : Kind == Shot ? 140.f : 195.f) * .045f;
    const float Rise =
        Kind == Clear ? std::min((17.f + 45.f * Power) * .045f, .17f * Distance)
                      : std::min(Distance * .095f,
                                 std::min(1.35f, std::max(Distance * Factor,
                                                          Ball.FlightDuration * Ball.FlightDuration * Gravity / 8.f)));
    Ball.Peak = Rise * 1.65f;
    Ball.Passer = Kind == Pass || Kind == Through ? Carrier : -1;
    Ball.Thrower = Carrier;
    Ball.bRequireRelease = Player.bThroughHeld;
    Ball.Carrier = -1;
    Ball.ChargeSeconds = 0;
}
void FSportMatch::ReturnBallFromCamp(FPoint Contact, float Height)
{
    LastBallExit = {Contact, Height, MatchBall.OrientationRadians, SimulationSeconds, TickNumber, MatchBall.FlightKind};
    MatchBall = {};
    RestartPickupTeam = -1;
    ReturnPropulsorSeats = 0;
    RestartRemaining = 1.25f;
}

void FSportMatch::AdvanceBall(const std::array<FSeatCommand, MaxPlayers> &Input)
{
    auto &Ball = MatchBall;
    if (Ball.PickupTeam >= 0)
    {
        Ball.PrioritySeconds = std::max(0.f, Ball.PrioritySeconds - RuleSeconds);
        if (Ball.PrioritySeconds <= .00001f)
        {
            Ball.PickupTeam = -1;
            ReturnPropulsorSeats = 0;
        }
    }
    if (Ball.Thrower >= 0 && !(Input[Ball.Thrower].Held & (Shot | Through | Clear)))
    {
        Ball.bRequireRelease = false;
    }
    if (Ball.Carrier >= 0)
    {
        const int PreviousCarrier = Ball.Carrier;
        for (int I = 0; I < PlayerCount; ++I)
        {
            auto &Defender = Players[I];
            const auto &Carrier = Players[PreviousCarrier];
            float At;
            if (Defender.Team != Carrier.Team && !Defender.bInLocker && !Defender.IsDown() &&
                Defender.bAdvancedByDash && !(Defender.DashContacts & (1u << PreviousCarrier)) &&
                FirstContact(Defender.Previous, Defender.Position, Carrier.Previous, Carrier.Position, 1.05f, At))
            {
                Defender.DashContacts |= 1u << PreviousCarrier;
                const float StepDistance = std::sqrt((Defender.Position - Defender.Previous).LengthSquared());
                if (Defender.DashTravel - (1.f - At) * StepDistance < 2.09f)
                {
                    continue;
                }
                FPoint Axis = UnitDirection(Defender.Velocity, Defender.Facing);
                FPoint Side{Axis.Y, -Axis.X};
                if ((Carrier.Position - Defender.Position).Dot(Side) < 0)
                {
                    Side = Side * -1.f;
                }
                Players[PreviousCarrier].Knock(Side, 7.8f);
                ++Defender.Stats.Steals;
                TakeBall(I, Input[I], false);
                return;
            }
        }
        const int Carrier = Ball.Carrier;
        auto &Player = Players[Carrier];
        const auto &Cmd = Input[Carrier];
        Ball.HeldSeconds += RuleSeconds;
        LastCarrySeconds = SimulationSeconds;
        ResolveChallengerSockets(Carrier);
        const FPoint Anchor = Player.BallCarryPosition(LastCarrySeconds);
        const float Exit = FSportCourt::BallCampExit(Ball.Position, Anchor, 0.f, 0.f, .37f);
        if (Exit <= 1.f) { ReturnBallFromCamp(Ball.Position.InterpolateTo(Anchor, Exit), 0.f); return; }
        Ball.Position = Anchor;
        if (Ball.ReleaseDelay > 0)
        {
            Ball.ReleaseDelay -= RuleSeconds;
            if (Ball.ReleaseDelay <= 0)
            {
                LaunchBall(Carrier);
            }
            return;
        }
        if (!(Cmd.Held & (Shot | Through | Clear)))
        {
            Ball.bRequireRelease = false;
        }
        Player.Receiver =
            SelectReceiver(Carrier, Player.Receiver, Cmd.Receiver && !Player.PreviousSelector ? Cmd.Receiver : 0);
        Player.PreviousSelector = Cmd.Receiver;
        if (!Ball.Charge)
        {
            if (Ball.bBufferPass || (Cmd.Pressed & Pass))
            {
                Ball.Charge = Pass;
            }
            else if (!Ball.bRequireRelease)
            {
                if (Cmd.Pressed & Shot)
                {
                    Ball.Charge = Shot;
                }
                else if (Cmd.Pressed & Through)
                {
                    Ball.Charge = Through;
                }
                else if (Cmd.Pressed & Clear)
                {
                    Ball.Charge = Clear;
                }
            }
            if (!Ball.Charge)
            {
                return;
            }
            Ball.ChargeSeconds = 0;
            Ball.Windup = Player.Facing;
            Ball.bBufferPass = false;
        }
        if (Cmd.Move.LengthSquared() > .025f)
        {
            Ball.Windup = Cmd.Move.Normalized();
        }
        if ((Cmd.Held & Ball.Charge) && !(Cmd.Released & Ball.Charge))
        {
            Ball.ChargeSeconds += RuleSeconds;
        }
        else if (Ball.HeldSeconds >= .1f)
        {
            ReleaseBall(Carrier, Ball.Charge);
        }
        return;
    }
    const FPoint Start = Ball.Position;
    const bool Flying = Ball.FlightSeconds > 0.f;
    Ball.OrientationRadians += Ball.SpinRadiansPerSecond * RuleSeconds;
    if (!Flying)
    {
        Ball.SpinRadiansPerSecond *= MatchMath::Exp(-5.2f * RuleSeconds);
        if (Ball.Velocity.LengthSquared() < .0001f)
        {
            Ball.Velocity = {};
            Ball.SpinRadiansPerSecond = 0.f;
        }
    }
    const float OldZ = Ball.Height;
    Ball.FlightAge += RuleSeconds;
    const float T = Ball.FlightDuration > 0 ? std::clamp(Ball.FlightAge / Ball.FlightDuration, 0.f, 1.f) : 1.f;
    const FPoint End = Flying ? Ball.FlightStart.InterpolateTo(Ball.FlightEnd, T) : Start + Ball.Velocity * RuleSeconds;
    Ball.Height = Flying ? 4.f * Ball.Peak * T * (1.f - T) : 0.f;
    float MinT = 0.f, MaxT = 1.f;
    if (Flying && Ball.FlightKind == FBall::Ejection && Ball.FlightAge < Ball.FlightDuration * .5f) { MinT = 2.f; }
    else if (Flying && (Ball.FlightKind == Clear || Ball.FlightKind == FBall::Ejection))
    {
        constexpr float Reach = .81f;
        if (OldZ > Reach && Ball.Height > Reach)
        {
            MinT = 2.f;
        }
        else if (OldZ > Reach)
        {
            MinT = (OldZ - Reach) / (OldZ - Ball.Height);
        }
        else if (Ball.Height > Reach)
        {
            MaxT = (Reach - OldZ) / (Ball.Height - OldZ);
        }
    }
    float Earliest = 2.f;
    int Catcher = -1;
    for (int I = 0; I < PlayerCount; ++I)
    {
        float At;
        const auto &P = Players[I];
        if (P.IsDown() || P.bInLocker || P.Recoil.Remaining > 0.f || P.CentreJump.StepsLeft > 0 ||
            (Ball.PickupTeam >= 0 && P.Team != Ball.PickupTeam) || (Ball.Thrower == I && Ball.FlightAge < .19f) ||
            MinT > MaxT)
        {
            continue;
        }
        const FPoint RelativeStart = Start - P.Previous;
        const FPoint RelativeEnd = End - P.Position;
        if (FirstContact(RelativeStart.InterpolateTo(RelativeEnd, MinT), RelativeStart.InterpolateTo(RelativeEnd, MaxT),
                         {}, {}, .855f, At))
        {
            At = MinT + At * (MaxT - MinT);
            if (At < Earliest)
            {
                Earliest = At;
                Catcher = I;
            }
        }
    }
    if (!Flying)
    {
        Ball.Velocity = Ball.Velocity * MatchMath::Exp(-5.2f * RuleSeconds);
    }
    const float CampExit = FSportCourt::BallCampExit(Start, End, OldZ, Ball.Height, .37f);
    const float ScoringPlane = FSportCourt::GoalLine() + .37f;
    float GoalTime = std::numeric_limits<float>::infinity();
    float GoalY = 0.f;
    if (std::abs(End.X) >= ScoringPlane && std::abs(Start.X) <= ScoringPlane && End.X != Start.X)
    {
        const float Crossing = (std::copysign(ScoringPlane, End.X) - Start.X) / (End.X - Start.X);
        GoalY = Start.Y + (End.Y - Start.Y) * Crossing;
        if (std::abs(GoalY) < FSportCourt::GoalHalfWidth() - .37f && OldZ + (Ball.Height - OldZ) * Crossing < 2.8f)
        {
            GoalTime = Crossing;
        }
    }
    if (std::min(OldZ, Ball.Height) < .76f)
    {
        FPoint Normal;
        const float Contact = FSportCourt::FirstCoverContact(Start, End, .37f, Normal);
        if (Contact <= 1.f && Contact < Earliest && Contact < GoalTime && Contact < CampExit)
        {
            Ball.Position = Start.InterpolateTo(End, Contact) + Normal * .001f;
            Ball.Velocity = (Ball.Velocity - Normal * (2.f * Ball.Velocity.Dot(Normal))) * .44f;
            Ball.FlightSeconds = Ball.Peak = Ball.Height = 0.f;
            return;
        }
    }
    if (GoalTime <= 1.f && GoalTime < Earliest && GoalTime <= CampExit)
    {
        LastScorer = End.X > 0.f ? 0 : 1;
        Scoreboard.Award(LastScorer);
        Finisher = Ball.Thrower >= 0 && Players[Ball.Thrower].Team == LastScorer ? Ball.Thrower : -1;
        Assistant = -1;
        if (Finisher >= 0)
        {
            ++Players[Ball.Thrower].Stats.Goals;
            if (Ball.Assistant >= 0 && Ball.Assistant != Ball.Thrower && Players[Ball.Assistant].Team == LastScorer)
            {
                Assistant = Ball.Assistant;
                ++Players[Assistant].Stats.Assists;
            }
        }
        LastGoal = TickNumber;
        LastGoalTime = SimulationSeconds;
        RestartPickupTeam = 1 - LastScorer;
        RecordReturnPropulsorSeats();
        RestartRemaining = FSportCourt::CollectionDelay(GoalY) + 1.25f;
        ImpactY = GoalY;
        Ball.Position = Start + (End - Start) * GoalTime;
        Ball.FlightSeconds = 0;
        return;
    }
    if (CampExit <= 1.f && CampExit <= Earliest)
    {
        ReturnBallFromCamp(Start.InterpolateTo(End, CampExit), OldZ + (Ball.Height - OldZ) * CampExit);
        return;
    }
    Ball.Position = End;
    Ball.FlightSeconds = Flying ? std::max(0.f, Ball.FlightDuration - Ball.FlightAge) : 0.f;
    if (Catcher >= 0)
    {
        Ball.Position = Start + (End - Start) * Earliest;
        auto& Defender = Players[Catcher];
        if (Flying && Ball.Thrower >= 0 && Players[Ball.Thrower].Team != Defender.Team && Ball.FlightKind != FBall::Ejection)
        {
            const float Sign = Defender.Team == 0 ? 1.f : -1.f;
            bool Saved = false;
            if (Ball.FlightKind == Shot && Ball.Velocity.X * Sign < -.001f)
            {
                const float SecondsToGoal = (-Sign * ScoringPlane - Ball.Position.X) / Ball.Velocity.X;
                const float Phase = std::clamp((Ball.FlightAge + SecondsToGoal) / Ball.FlightDuration, 0.f, 1.f);
                Saved = SecondsToGoal >= 0.f && SecondsToGoal <= Ball.FlightDuration - Ball.FlightAge + .02f
                    && std::abs(Ball.Position.Y + SecondsToGoal * Ball.Velocity.Y) < FSportCourt::GoalHalfWidth() - .37f
                    && 4.f * Ball.Peak * Phase * (1.f - Phase) < 2.8f;
            }
            if (Saved) { ++Defender.Stats.Saves; }
            else { ++Defender.Stats.Steals; }
        }
        TakeBall(Catcher, Input[Catcher], !Flying);
        return;
    }
    const FPoint Clip = FSportCourt::Clip(End, .37f);
    if ((Clip - End).LengthSquared() > 0)
    {
        const FPoint Normal = UnitDirection(End - Clip, {1, 0});
        Ball.Position = Clip;
        Ball.Velocity = (Ball.Velocity - Normal * (2.f * Ball.Velocity.Dot(Normal))) * .46f;
        Ball.FlightSeconds = Ball.Peak = Ball.Height = 0;
    }
    else if (Flying && Ball.FlightSeconds <= 0.f)
    {
        Ball.Velocity = Ball.Velocity * .26f;
        Ball.Height = Ball.Peak = 0;
    }
}
} // namespace Skirmball
