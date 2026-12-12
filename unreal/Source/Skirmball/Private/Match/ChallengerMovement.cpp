#include "SportMatch.h"
#include "MatchMath.h"
#include "SportCourt.h"

namespace Skirmball
{
namespace
{
constexpr float HalfStep = 1.f / 120.f;
FPoint Right(FPoint V)
{
    return {V.Y, -V.X};
}

void Detach(FChallenger &P)
{
    P.Cover = -1;
    P.Exposure = 0;
    P.CoverExit = 0;
    P.bPeeking = false;
}

void Attach(FChallenger &P)
{
    float Best = 1.2f;
    for (int I = 0; I < FSportCourt::WallCount(); ++I)
    {
        FPoint Nearest, Tangent;
        float Station;
        const float Gap = FSportCourt::NearestWall(I, P.Position, Nearest, Station) - FSportCourt::WallRadius(I);
        if (Gap >= Best)
        {
            continue;
        }
        Best = Gap;
        P.Cover = I;
        P.CoverStation = Station;
        FSportCourt::WallAt(I, Station, Tangent);
        P.CoverSide = (P.Position - Nearest).Dot(Right(Tangent)) < 0 ? -1.f : 1.f;
    }
}

void AlongCover(FChallenger &P, FPoint Move, bool Use, FPoint Focus, const FChallenger *Roster, int Count)
{
    FPoint Tangent;
    FSportCourt::WallAt(P.Cover, P.CoverStation, Tangent);
    const float Length = FSportCourt::WallLength(P.Cover);
    if (!P.CoverExit)
    {
        P.CoverStation = std::clamp(P.CoverStation + Move.Dot(Tangent) * 3.15f * HalfStep, 0.f, Length);
    }
    const FPoint Anchor = FSportCourt::WallAt(P.Cover, P.CoverStation, Tangent);
    const FPoint Outward = Right(Tangent) * P.CoverSide;
    if (Use && !P.CoverExit)
    {
        if (std::min(P.CoverStation, Length - P.CoverStation) > 1.17f)
        {
            Detach(P);
            P.Facing = Outward;
            P.Position = FSportCourt::Constrain(P.Position + Outward * .48f, .49f);
            return;
        }
        P.CoverExit = P.CoverStation < Length * .5f ? -1 : 1;
    }
    const FPoint End = FSportCourt::WallAt(P.Cover, P.CoverExit < 0 ? 0.f : Length, Tangent);
    const float Clear = FSportCourt::WallRadius(P.Cover) + .50f;
    const FPoint Outside = End + Right(Tangent) * (P.CoverSide * Clear) + Tangent * (P.CoverExit * .99f);
    bool Available = true;
    if (Use)
    {
        for (int I = 0; I < Count; ++I)
        {
            const auto &Other = Roster[I];
            if (&Other != &P && !Other.IsDown() && !Other.bInLocker && (Other.Position - Outside).LengthSquared() < 1.02f)
            {
                Available = false;
                break;
            }
        }
    }
    const float Target = Use && Available ? 1.f : 0.f;
    P.Exposure += std::clamp(Target - P.Exposure, -HalfStep * 7, HalfStep * 7);
    const FPoint Base = Anchor + Outward * Clear;
    P.Position = Base + (Outside - Base) * P.Exposure;
    if (!Use && P.Exposure <= 0.f)
    {
        P.CoverExit = 0;
    }
    P.bPeeking = P.Exposure > .8f && Use && Available;
    P.Facing = Outward;
    if (P.bPeeking)
    {
        const FPoint Forward = Outward * (-1.f);
        const float Angle = std::clamp(MatchMath::Atan2(Forward.X * Focus.Y - Forward.Y * Focus.X, Forward.Dot(Focus)),
                                       -.78539816f, .78539816f);
        const float Cos = MatchMath::Cos(Angle), Sin = MatchMath::Sin(Angle);
        P.Facing = {Forward.X * Cos - Forward.Y * Sin, Forward.X * Sin + Forward.Y * Cos};
    }
}

void StepAt120Hz(FChallenger &P, const FSeatCommand &Command, FPoint Look, uint8_t Edges, bool Carrying, const FChallenger *Roster,
                 int Count)
{
    const FPoint Start = P.Position;
    const FPoint Move = Command.Move.Limited();
    P.LastMove = Command.Move;
    P.Focus = Command.Focus;
    P.DashCooldown -= HalfStep;
    P.DashWindow -= HalfStep;
    if (P.DashWindow <= 0)
    {
        P.DashChain = 0;
    }
    if (P.CentreJump.StepsLeft > 0)
    {
        const float Exit = P.CentreJump.ExitCentimetres * .01f;
        P.Position.X += (Exit - P.Position.X) / P.CentreJump.StepsLeft;
        --P.CentreJump.StepsLeft;
        P.Velocity = (P.Position - Start) / HalfStep;
        P.Sight = Look;
        if (P.CentreJump.StepsLeft == 0)
        {
            P.CentreJump = {};
            P.Velocity = {};
        }
        return;
    }
    const bool FireHeld = (Command.Held & EAction::Fire) != 0;
    const bool HasLook = Command.Aim.LengthSquared() > .025f;
    if (!P.bGuard) { P.Sight = Look; }
    if (P.Recoil.Remaining > 0.f)
    {
        const float Remaining = std::max(0.f, P.Recoil.Remaining - HalfStep);
        const float Travel = P.Recoil.Scale * (P.Recoil.Remaining * P.Recoil.Remaining - Remaining * Remaining);
        P.Position = FSportCourt::Constrain(P.Position + P.Recoil.Axis * Travel, .49f);
        P.Recoil.End = P.Position;
        if (P.bGuard || (!HasLook && Command.Focus < 34 && !FireHeld)) { P.Sight = P.Facing; }
        P.Recoil.Remaining = Remaining;
        P.Velocity = Remaining > 0.f ? (P.Position - Start) / HalfStep : FPoint{};
        return;
    }
    if ((Edges & Dash) && P.DashCooldown <= 0 && P.DashChain < 3)
    {
        Detach(P);
        P.DashDirection = UnitDirection(Move, P.Facing);
        P.DashSeconds = .235f;
        P.DashSpeed = 17.8f;
        const float TeamSign = P.Team == 0 ? 1.f : -1.f;
        const FPoint FromGoal = P.Position - FPoint{-TeamSign * FSportCourt::AreaCentreX(), 0};
        if (P.bGuard && FromGoal.X * TeamSign >= 0.f && FromGoal.LengthSquared() <= FSportCourt::AreaRadius() * FSportCourt::AreaRadius()
            && std::abs(Move.Y) > .3f && std::abs(Move.Y) >= std::abs(Move.X))
        {
            const float Lateral = std::copysign(FSportCourt::GoalHalfWidth() - .45f, Move.Y) - P.Position.Y;
            P.DashDirection = {0, Lateral == 0.f ? 0.f : std::copysign(1.f, Lateral)};
            P.DashSpeed = std::min(FChallenger::CounterDashSpeedLimit, std::abs(Lateral) / .16f);
            P.DashSeconds = P.DashSpeed > .01f ? std::abs(Lateral) / P.DashSpeed : 0.f;
        }
        P.DashCooldown = .215f;
        P.DashWindow = .59f;
        ++P.DashChain;
        P.DashContacts = 0;
        P.DashTravel = 0;
    }
    if ((Edges & Shot) && !Carrying && !P.bGuard && P.DashSeconds <= 0)
    {
        if (P.Cover >= 0)
        {
            Detach(P);
        }
        else
        {
            Attach(P);
        }
    }
    if (Carrying || P.bGuard)
    {
        Detach(P);
    }
    const bool Aimed = P.bGuard || Command.Focus > 33 || FireHeld;
    if (P.Cover >= 0)
    {
        AlongCover(P, Move, Command.Focus > 35 || FireHeld, P.Sight, Roster, Count);
        P.Sight = P.Facing;
    }
    else
    {
        if (Aimed)
        {
            P.Facing = UnitDirection(Look, P.Facing);
        }
        else if (Move.LengthSquared() > .025f)
        {
            const FPoint To = Move.Normalized();
            P.Facing = UnitDirection(P.Facing + (To - P.Facing) * (1.f - MatchMath::Exp(-17.f * HalfStep)), To);
        }
        if (P.DashSeconds > 0)
        {
            P.bAdvancedByDash = true;
            const float Duration = std::min(HalfStep, P.DashSeconds);
            P.Position = FSportCourt::ConstrainRunner(P.Position, P.Position + P.DashDirection * (P.DashSpeed * Duration), P.Team, Carrying);
            P.DashTravel += std::sqrt((P.Position - Start).LengthSquared());
            P.DashSeconds = std::max(0.f, P.DashSeconds - HalfStep);
        }
        else
        {
            const float Rate = P.bGuard ? 4.9f : Move.LengthSquared() > .86f * .86f && !Aimed ? FChallenger::RunningSpeed : 3.85f;
            const FPoint Desired = Move * (Rate * (P.Personal.BoostSeconds > 0.f ? 1.65f : 1.f));
            P.Velocity = P.Velocity + (Desired - P.Velocity) * (1.f - MatchMath::Exp(-17.f * HalfStep));
            P.Position = FSportCourt::ConstrainRunner(P.Position, P.Position + P.Velocity * HalfStep, P.Team, Carrying);
        }
        if (P.bGuard || (!Aimed && Command.Aim.LengthSquared() < .025f))
        {
            P.Sight = P.Facing;
        }
    }
    P.Velocity = (P.Position - Start) / HalfStep;
}
}

void FSportMatch::AdvanceMovementHalf(FChallenger& Player, const FSeatCommand& Command, FPoint Look, bool Carrying, const FChallenger* Roster, int Count)
{
    Player.Previous = Player.Position;
    Player.bAdvancedByDash = false;
    StepAt120Hz(Player, Command, Look, Command.Pressed, Carrying, Roster, Count);
}

void FChallenger::Repel(FPoint Edge, FPoint Outward, float Now, ECourtBoundary Boundary)
{
    const float Depth = std::max(0.f, (Edge - Position).Dot(Outward));
    Recoil.Boundary = Boundary;
    Recoil.Axis = Outward;
    Recoil.Contact = Edge;
    Recoil.Start = Recoil.End = Position;
    Recoil.StartSeconds = Now;
    Recoil.Remaining = .24f + Depth / 30.f;
    Recoil.Scale = (Depth + 7.f) / (Recoil.Remaining * Recoil.Remaining);
    Recoil.TrailUntil = Now + Recoil.Remaining + FBoundaryRecoil::TrailSeconds;
    Velocity = {};
    DashSeconds = 0.f;
    bAdvancedByDash = false;
    Detach(*this);
}

void FChallenger::Knock(FPoint Axis, float Speed)
{
    Impulse = UnitDirection(Axis, Sight) * Speed;
    ImpulseSeconds = .19f;
}

void FChallenger::CrossLockerThreshold(bool Inside)
{
    bInLocker = Inside;
    Detach(*this);
    bGuard = false;
    Lock = -1;
    bGroundAim = bWeaponCursor = bManualCursor = bCursorHeld = bCursorReady = false;
}

void FChallenger::Place(FPoint At)
{
    Recoil = {};
    CentreJump = {};
    Position = Previous = At;
    Velocity = {};
    DashSeconds = 0.f;
    Detach(*this);
}

void FSportMatch::AdvanceMovement(FChallenger &P, const FSeatCommand &Command, bool Carrying, const FChallenger *Roster,
                                  int Count)
{
    P.StartPose = FChallengerPose::Read(P);
    P.Previous = P.Position;
    P.bAdvancedByDash = false;
    // The referee accepts one command at 60 Hz. Integrate the authored movement twice, with edges on the first step.
    const FPoint Look = Command.Aim.LengthSquared() > .025f ? Command.Aim.Normalized() : P.Sight;
    StepAt120Hz(P, Command, Look, Command.Pressed, Carrying, Roster, Count);
    P.HalfPose = FChallengerPose::Read(P);
    P.bHasPosePair = true;
    StepAt120Hz(P, Command, Look, 0, Carrying, Roster, Count);
}
}
