using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class ExhibitionReference
{
    internal static void Record(Func<int, SportMatch> createMatch, int steps, string output)
    {
        var match = createMatch(4);
        match.ConfigureAi(AiLevel.Medium, AiLevel.Medium, AiLevel.Medium);
        var input = new SportInput[8];
        var human = new bool[8];
        using var writer = new StreamWriter(output);
        for (int step=0; step<steps && !match.Finished; ++step)
        {
            match.Step(input, human, 1f/120);
            writer.WriteLine(FormattableString.Invariant($"match {step} {match.Score(0)} {match.Score(1)} {match.Ball.Owner} {match.Ball.Position.X:R} {match.Ball.Position.Y:R} {match.Fleet.Units.Count} {match.Combat.Shots.Count}"));
            foreach (var p in match.Players)
                writer.WriteLine(FormattableString.Invariant($"player {step} {p.Id} {p.Health} {p.Position.X:R} {p.Position.Y:R} {p.Sight.X:R} {p.Sight.Y:R} {p.Last.Move.X:R} {p.Last.Move.Y:R}"));
            foreach (var u in match.Fleet.Units.OrderBy(unit=>unit.Id))
                writer.WriteLine(FormattableString.Invariant($"robot {step} {u.Id} {(int)u.Role} {u.Health} {u.Position.X:R} {u.Position.Y:R} {u.Heading.X:R} {u.Heading.Y:R} {u.Age:R}"));
        }
    }
}
