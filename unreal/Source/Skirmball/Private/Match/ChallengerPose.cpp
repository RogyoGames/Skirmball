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
