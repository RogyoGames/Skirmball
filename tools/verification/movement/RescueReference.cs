#if SEEDED_SPORT_MATCH
using System.Numerics;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class RescueReference
{
    internal static void Record(Func<int, SportMatch> createMatch, string output, bool optics = false)
    {
        using var writer = new StreamWriter(output);
        var match = createMatch(2);
        match.ConfigureAi(AiLevel.Inactive, AiLevel.Inactive, AiLevel.Inactive);
        match.Players[0].Motor.Place(new Vector2(-13, 7));
        match.Players[2].Motor.Place(new Vector2(18, -8));
        var input = new SportInput[4];
        bool[] human = [true, true, true, true];
        var down = new bool[2];
        var recovered = new bool[2];
        var exited = new bool[2];
        var phases = new int[2];
        for (int step = 0; step < 1200; ++step)
        {
            for (int team = 0; team < 2; ++team)
                if (!down[team]) match.Combat.Fire(match.Players[2 * team].Position, new Vector2(.1f, 0), -1, .05f, .19f, 0);
            match.Step(input, human, 1f/120);
            for (int team = 0; team < 2; ++team)
            {
                var p = match.Players[2 * team];
                down[team] |= p.Down;
                recovered[team] |= down[team] && !p.Down && p.Health == 1;
                string row = FormattableString.Invariant($"{(team == 0 ? "aqua" : "coral")} {step} {p.Health} {(p.Transported ? 1 : 0)} {p.Transfer:R} {p.Position.X:R} {p.Position.Y:R} {p.DownAge:R}");
                var u = match.Fleet.Units.FirstOrDefault(unit => unit.Rescue != null && unit.Passenger == 2 * team);
                if (u != null)
                {
                    var mission = u.Rescue;
                    phases[team] |= 1 << (int)mission.Phase;
                    if (optics && (mission.Phase == RescuePhase.Pickup || mission.Phase == RescuePhase.Delivery))
                    {
                        var aim = mission.ScanAxis;
                        var target = mission.ScanTarget;
                        row += FormattableString.Invariant($" {mission.ScanProgress:R} {target.X:R} {target.Y:R} {aim.X:R} {aim.Y:R}");
                    }
                    row += FormattableString.Invariant($" {(int)mission.Phase} {u.Gate} {mission.ExitGate} {u.Position.X:R} {u.Position.Y:R} {u.Heading.X:R} {u.Heading.Y:R}");
                }
                else { row += " -1"; exited[team] |= recovered[team]; }
                writer.WriteLine(row);
            }
        }
        if (phases.Any(mask => mask != 127) || exited.Any(value => !value))
            throw new InvalidOperationException("The two complete rescue missions were not exercised.");
    }
}
#endif
