using System.Globalization;
using System.Numerics;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class BallReference
{
    internal static void Record(Func<int, SportMatch> createMatch, string scenarios, string output)
    {
        using var trace = new StreamWriter(output);
        using var poses = new StreamWriter(output + ".poses");
        foreach (var line in File.ReadLines(scenarios))
        {
            if (string.IsNullOrWhiteSpace(line) || line.StartsWith('#')) continue;
            var fields = line.Split(' ', StringSplitOptions.RemoveEmptyEntries);
            var name = fields[0];
            float At(int i) => float.Parse(fields[i], CultureInfo.InvariantCulture);
            int kind = (int)At(1);
            var match = createMatch(2);
            var inputs = new SportInput[4];
            var human = new[] {true,true,true,true};
            match.Players[0].Motor.Place(Vector2.Zero);
            match.Players[1].Motor.Place(new Vector2(At(4),At(5)));
            match.Players[2].Motor.Place(new Vector2(At(6),At(7)));
            match.Players[3].Motor.Place(new Vector2(22,-9));
            for (int step=0; step<190; ++step)
            {
                bool held=step>=At(2) && step<At(3);
                var move=held && step>=19 ? new Vector2(At(8),At(9)) : Vector2.Zero;
                inputs[0]=new SportInput(move,Vector2.Zero,cross:held && kind==1,triangle:held && kind==2,
                    square:held && kind==4,clearance:held && kind==32);
                inputs[1]=new SportInput(name=="crossing-receiver" && step<85 ? Vector2.UnitY : Vector2.Zero,Vector2.Zero);
                match.Step(inputs,human,1f/120);
                var ball=match.Ball;
                foreach (var player in match.Players)
                {
                    var g = ball.Gesture(player.Id);
                    var motor = player.Motor;
                    float[] channels = [match.Time, player.Position.X, player.Position.Y, player.Last.Move.X, player.Last.Move.Y,
                        motor.Facing.X, motor.Facing.Y, player.Sight.X, player.Sight.Y, (int)player.Kit.Active, player.Team,
                        motor.Dashing ? 1 : 0, player.Last.Aim > .13f ? 1 : 0, 0, player.Guard ? 1 : 0,
                        ball.Owner == player.Id ? 1 : 0, (int)g.Kind, g.Time, g.Direction.X, g.Direction.Y,
                        motor.Covered && !motor.Peeking ? 1 : 0, g.Pickup ? 1 : 0, g.Power, player.Healing ? 1 : 0,
                        player.Boost > 0 ? 1 : 0, Math.Max(player.Shield, player.Reflector), player.Down ? 1 : 0,
                        player.ShotAge, motor.DashTravel / 19f, g.Contact.X, g.Contact.Y, g.ContactYaw];
                    if (ball.Owner == player.Id && ball.Charge == ThrowKind.Shot)
                    {
                        float t = Math.Clamp(ball.Power * .65f / .48f, 0, 1);
                        channels[16] = (int)ThrowKind.Shot;
                        channels[17] = (-.76f + .63f * (t*t*(3-2*t))) * (.52f + .48f * ball.Power);
                        channels[22] = ball.Power;
                    }
                    poses.WriteLine(name+" "+step+" "+player.Id+" "+string.Join(" ",channels.Select(v=>v.ToString("R"))));
                }
                var gesture=ball.Gesture(0);
                var sample = FormattableString.Invariant($"{name} {step} {ball.Owner} {(int)ball.Charge} {(ball.Flying?1:0)} {ball.Position.X:R} {ball.Position.Y:R} {ball.Height:R} {(gesture.Pickup?1:0)} {gesture.Time:R}");
#if !LEGACY_SPORT_MATCH
                sample += FormattableString.Invariant($" {ball.Orientation:R}");
#endif
                trace.WriteLine(sample);
            }
        }
    }
}
