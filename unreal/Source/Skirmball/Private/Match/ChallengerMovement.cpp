#include "SportMatch.h"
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
        const float Angle = std::clamp(std::atan2(Forward.X * Focus.Y - Forward.Y * Focus.X, Forward.Dot(Focus)),
                                       -.78539816f, .78539816f);
        const float Cos = std::cos(Angle), Sin = std::sin(Angle);
        P.Facing = {Forward.X * Cos - Forward.Y * Sin, Forward.X * Sin + Forward.Y * Cos};
    }
}

void StepAt120Hz(FChallenger &P, const FSeatCommand &Command, uint8_t Edges, bool Carrying, const FChallenger *Roster,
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
    if ((Edges & Dash) && P.DashCooldown <= 0 && P.DashChain < 3)
    {
        Detach(P);
        P.DashDirection = UnitDirection(Move, P.Facing);
        P.DashSeconds = .235f;
        P.DashCooldown = .215f;
        P.DashWindow = .59f;
        ++P.DashChain;
        P.DashContacts = 0;
        P.DashTravel = 0;
    }
    const bool FireHeld = (Command.Held & EAction::Fire) != 0;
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
    if (Command.Aim.LengthSquared() > .025f)
    {
        P.Sight = UnitDirection(Command.Aim, P.Sight);
    }
    if (P.Cover >= 0)
    {
        AlongCover(P, Move, Command.Focus > 35 || FireHeld, P.Sight, Roster, Count);
        P.Sight = P.Facing;
    }
    else
    {
        if (Aimed)
        {
            P.Facing = UnitDirection(P.Sight, P.Facing);
        }
        else if (Move.LengthSquared() > .025f)
        {
            const FPoint To = UnitDirection(Move, P.Facing);
            P.Facing = UnitDirection(P.Facing + (To - P.Facing) * (1.f - std::exp(-17.f * HalfStep)), To);
        }
        if (P.DashSeconds > 0)
        {
            P.bAdvancedByDash = true;
            const float Duration = std::min(HalfStep, P.DashSeconds);
            P.Position = FSportCourt::Constrain(P.Position + P.DashDirection * (17.8f * Duration), .49f);
            P.DashTravel += std::sqrt((P.Position - Start).LengthSquared());
            P.DashSeconds = std::max(0.f, P.DashSeconds - HalfStep);
        }
        else
        {
            const float Rate = Move.LengthSquared() > .86f * .86f && !Aimed ? 6.1f : 3.85f;
            const FPoint Desired = Move * (Rate * (P.Personal.BoostSeconds > 0.f ? 1.65f : 1.f));
            P.Velocity = P.Velocity + (Desired - P.Velocity) * (1.f - std::exp(-17.f * HalfStep));
            P.Position = FSportCourt::Constrain(P.Position + P.Velocity * HalfStep, .49f);
        }
        if (!Aimed && Command.Aim.LengthSquared() < .025f)
        {
            P.Sight = P.Facing;
        }
    }
    P.Velocity = (P.Position - Start) * (1.f / HalfStep);
}
}

void FSportMatch::AdvanceMovementHalf(FChallenger& Player, const FSeatCommand& Command, bool Carrying, const FChallenger* Roster, int Count)
{
    Player.Previous = Player.Position;
    Player.bAdvancedByDash = false;
    StepAt120Hz(Player, Command, Command.Pressed, Carrying, Roster, Count);
}

void FChallenger::Place(FPoint At)
{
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
    StepAt120Hz(P, Command, Command.Pressed, Carrying, Roster, Count);
    P.HalfPose = FChallengerPose::Read(P);
    P.bHasPosePair = true;
    StepAt120Hz(P, Command, 0, Carrying, Roster, Count);
}
}
