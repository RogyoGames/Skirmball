#if SEEDED_SPORT_MATCH
using BigCrimeToon.Runtime.Gameplay.Skirmball;
using System.Numerics;

internal static class FleetServiceReference
{
    internal static void Record(Func<int, SportMatch> createMatch, string file)
    {
        var match = createMatch(2);
        match.ConfigureAi(AiLevel.Inactive, AiLevel.Inactive, AiLevel.Inactive);
        match.Fleet.Reinforced = true;
        var input = new SportInput[4];
        bool[] human = [true, true, true, true];
        bool boosted = false, wiped = false, returned = false;
        int targeted = 0, lastTarget = -1;
        using var output = new StreamWriter(file);
        for (int step = 0; step < 21600; ++step)
        {
            foreach (var robot in match.Fleet.Units)
            {
                if (robot.Service || robot.Health == 0 || robot.InCorridor || robot.FieldAge < 1.7f ||
                    (targeted >= 16 && robot.Id != lastTarget)) continue;
                if (robot.Id != lastTarget) { ++targeted; lastTarget = robot.Id; }
                for (int shot = 0; shot < 25; ++shot)
                    match.Combat.Fire(robot.Position, new Vector2(.12f, 0), 0, .04f, .19f, 0);
                break;
            }
            match.Step(input, human, 1f/120);
            var cleaner = match.Fleet.Units.FirstOrDefault(u => u.Role == FleetRole.Cleaner);
            output.Write($"service {step} {match.Fleet.Dirt.Count} {cleaner?.Id ?? -1}");
            if (cleaner != null)
            {
                output.Write($" {cleaner.Gate} {(cleaner.Wiping ? 1 : 0)} {cleaner.ServiceBoost:R} {cleaner.Position.X:R} {cleaner.Position.Y:R}");
                boosted |= cleaner.ServiceBoost >= 1;
                wiped |= cleaner.Wiping;
            }
            foreach (var mark in match.Fleet.Dirt)
                output.Write($" {(int)mark.Model} {mark.Stamp} {mark.Size.X:R} {mark.Size.Y:R} {mark.Position.X:R} {mark.Position.Y:R} {mark.Cleaning:R}");
            output.WriteLine();
            if (wiped && cleaner == null && match.Fleet.Dirt.Count == 0) { returned = true; break; }
        }
        if (!boosted || !returned) throw new InvalidOperationException("The cleaner did not clear the backlog and leave the arena.");
    }
}
#endif
