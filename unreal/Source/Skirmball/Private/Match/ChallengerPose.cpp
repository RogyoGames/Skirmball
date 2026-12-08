#include "ChallengerPose.h"
#include "SportMatch.h"

namespace Skirmball
{
FChallengerPose FChallengerPose::Read(const FChallenger &Body)
{
    return {Body.Position,   Body.Facing,     Body.Sight,
            Body.LastMove,   Body.DashTravel, Body.DashSeconds > 0.f,
            Body.Focus > 33, Body.bGuard,     Body.Cover >= 0 && !Body.bPeeking};
}

FChallengerPose FChallengerPose::Sample(const FChallengerPose &Start, const FChallengerPose &End, float Fraction)
{
    if (Fraction <= 0.f)
    {
        return Start;
    }
    if (Fraction >= 1.f)
    {
        return End;
    }
    auto Direction = [Fraction](FPoint A, FPoint B) {
        const FPoint V = A + (B - A) * Fraction;
        return V.LengthSquared() > .00001f ? V * (1.f / std::sqrt(V.LengthSquared())) : B;
    };
    FChallengerPose Pose = Start;
    Pose.Position = Start.Position + (End.Position - Start.Position) * Fraction;
    Pose.Facing = Direction(Start.Facing, End.Facing);
    Pose.Sight = Direction(Start.Sight, End.Sight);
    Pose.DashTravel = Start.DashTravel + (End.DashTravel - Start.DashTravel) * Fraction;
    return Pose;
}

void FSportMatch::WriteChallengerDrawing(int Seat, const FChallengerPose& Pose, float Time, float (&Channels)[32]) const
{
    const auto& Body = Player(Seat);
    Pose.Write(Channels);
    Channels[0] = Time;
    const bool Carrying = MatchBall.Carrier == Seat;
    const FChallengerActionPose Action {
        static_cast<int>(Body.Kit.Active()), Body.Team, Body.Gesture, Carrying, Body.bGather, Body.Personal.Healing,
        Body.Personal.BoostSeconds > 0, Body.IsDown(), Body.GestureAge, Body.GesturePower, Body.WeaponAge,
        float(std::max(Body.Personal.Shield, Body.Personal.Reflector)),
        Carrying && MatchBall.Charge == Shot ? std::clamp(MatchBall.ChargeSeconds / .65f, 0.f, 1.f) : -1.f,
        Body.ThrowDirection, Body.Contact, Body.ContactYaw};
    Action.Write(Channels);
}

void FChallengerActionPose::Write(float (&Channels)[32]) const
{
    Channels[9] = Equipment;
    Channels[10] = Team;
    Channels[15] = Carrying;
    Channels[16] = Gesture;
    Channels[17] = GestureAge;
    Channels[18] = ThrowDirection.X;
    Channels[19] = ThrowDirection.Y;
    Channels[21] = Gathering;
    Channels[22] = GesturePower;
    if (ShotCharge >= 0.f)
    {
        const float T = std::clamp(ShotCharge * .65f / .48f, 0.f, 1.f);
        const float Ease = T*T*(3.f-2.f*T);
        Channels[16] = 3;
        Channels[17] = (-.76f + .63f * Ease) * (.52f + .48f * ShotCharge);
        Channels[22] = ShotCharge;
    }
    Channels[23] = Healing;
    Channels[24] = Boosted;
    Channels[25] = Defence;
    Channels[26] = Down;
    Channels[27] = WeaponAge;
    Channels[29] = Contact.X;
    Channels[30] = Contact.Y;
    Channels[31] = ContactYaw;
}

void FChallengerPose::Write(float (&Channels)[32]) const
{
    Channels[1] = Position.X;
    Channels[2] = Position.Y;
    Channels[3] = Move.X;
    Channels[4] = Move.Y;
    Channels[5] = Facing.X;
    Channels[6] = Facing.Y;
    Channels[7] = Sight.X;
    Channels[8] = Sight.Y;
    Channels[11] = Dashing;
    Channels[12] = Aiming;
    Channels[14] = Guard;
    Channels[20] = Braced;
    Channels[28] = DashTravel / 19.f;
}
}
