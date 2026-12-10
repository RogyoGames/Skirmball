#if SEEDED_SPORT_MATCH
using System.Numerics;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class PlacementReference
{
    internal static void Record(Func<int, SportMatch> createMatch, string output, int[]? openingStepsPerFrame = null)
    {
        var match = createMatch(2);
        var tools = new[] { SportCapacity.Grenade, SportCapacity.Turret, SportCapacity.Drone };
        var body = match.Players[0];
        var input = new SportInput[match.Players.Count];
        var human = Enumerable.Repeat(true, input.Length).ToArray();
        int equipped = -1, renderedFrames = 0;
        if (openingStepsPerFrame?.Any(steps => steps < 1 || steps > 12) == true)
            throw new ArgumentOutOfRangeException(nameof(openingStepsPerFrame), "The approved player caps frame time at 100 ms.");
        using var writer = new StreamWriter(output);
        writer.WriteLine("time,tool,aiming,aim_x,aim_y,shots,landing_x,landing_y,emitters");
        while (match.Time < 5.7f)
        {
            int tool = Math.Min(2, (int)match.Time / 2);
            if (tool != equipped)
            {
                body.Motor.Place(new Vector2(-3, -2));
                body.Kit.Equip(tools[tool], true);
                equipped = tool;
            }
            float phase = match.Time - tool * 2;
            input[0] = new SportInput(Vector2.Zero, phase < .60f ? Vector2.UnitX : Vector2.Zero,
                phase >= .15f ? 1 : 0, phase >= .68f && phase < .76f);
            // The approved player samples controls once per rendered update and runs 120 Hz rules.
            int steps = openingStepsPerFrame != null && renderedFrames < openingStepsPerFrame.Length
                ? openingStepsPerFrame[renderedFrames] : 1;
            ++renderedFrames;
            for (int step = 0; step < steps; ++step)
            {
                match.Step(input, human, 1f / 120);
                var shots = match.Combat.Shots;
                var landing = shots.Count > 0 ? shots[0].Landing : Vector2.Zero;
                writer.WriteLine($"{match.Time:R},{tool},{body.GroundAim},{body.GroundPoint.X:R},{body.GroundPoint.Y:R},{shots.Count},{landing.X:R},{landing.Y:R},{match.Combat.Emitters.Count}");
            }
        }
    }
}
#endif
