using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class ChallengerPoseReference
{
    internal static float[] Channels(SportMatch match, SportChallenger player)
    {
        var ball = match.Ball;
        var g = ball.Gesture(player.Id);
        var motor = player.Motor;
        float[] channels = [match.Time, player.Position.X, player.Position.Y, player.Last.Move.X, player.Last.Move.Y,
            motor.Facing.X, motor.Facing.Y, player.Sight.X, player.Sight.Y, (int)player.Kit.Active, player.Team,
            motor.Dashing ? 1 : 0, player.Last.Aim > .13f ? 1 : 0, 0, player.Guard ? 1 : 0,
            ball.Owner == player.Id ? 1 : 0, (int)g.Kind, g.Time, g.Direction.X, g.Direction.Y,
            motor.Covered && !motor.Peeking ? 1 : 0, g.Pickup ? 1 : 0, g.Power, player.Healing ? 1 : 0,
            player.Boost > 0 ? 1 : 0, Math.Max(player.Shield, player.Reflector), player.Down ? 1 : 0,
            player.ShotAge, motor.DashTravel / 19f, g.Contact.X, g.Contact.Y, g.ContactYaw];
#if SEEDED_SPORT_MATCH
        channels[13] = (player.Transported ? -1 : 1) * (1 + player.HealRemaining / (float)SportChallenger.HealCapacity);
        channels[23] = player.HealMount;
        channels[25] = player.FieldReserve;
        channels[26] = player.Down ? player.DownAge + .001f : 0;
#endif
        if (ball.Owner == player.Id && ball.Charge == ThrowKind.Shot)
        {
            float t = Math.Clamp(ball.Power * .65f / .48f, 0, 1);
            channels[16] = (int)ThrowKind.Shot;
            channels[17] = (-.76f + .63f * (t*t*(3-2*t))) * (.52f + .48f * ball.Power);
            channels[22] = ball.Power;
        }
        return channels;
    }
}
