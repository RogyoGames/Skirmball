using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class ExhibitionReference
{
    internal static void Record(Func<int, SportMatch> createMatch, int steps, string output, int firstShotStep = -1, string? drawingProgram = null)
    {
        var match = createMatch(4);
        match.ConfigureAi(AiLevel.Medium, AiLevel.Medium, AiLevel.Medium);
        var input = new SportInput[8];
        var human = new bool[8];
#if SEEDED_SPORT_MATCH
        using var drawings = drawingProgram == null ? null : new DrawnChallengerReference(drawingProgram, input.Length);
#endif
        using var writer = new StreamWriter(output);
        using var hulls = firstShotStep >= 0 ? new StreamWriter(output + ".wrecks") : null;
        for (int step=0; step<steps && !match.Finished; ++step)
        {
            match.Step(input, human, 1f/120);
#if SEEDED_SPORT_MATCH
            if (drawings != null)
            {
                foreach (var player in match.Players)
                    drawings.Complete(player, ChallengerPoseReference.Channels(match, player));
            }
#endif
            if (firstShotStep >= 0)
            {
                if (step < firstShotStep) continue;
                foreach (var mark in match.Fleet.Dirt)
                    hulls!.WriteLine(FormattableString.Invariant($"{step} {mark.Stamp} {(int)mark.Model} {mark.Created:R} {mark.Position.X:R} {mark.Position.Y:R} {mark.WreckPosition.X:R} {mark.WreckPosition.Y:R} {mark.Cleaning:R}"));
                for (int i = 0; i < match.Combat.Shots.Count; i++)
                {
                    var s = match.Combat.Shots[i];
                    writer.WriteLine(FormattableString.Invariant($"{step} {i} {s.Team} {s.Style} {s.CreditedPlayer} {s.Age:R} {s.Life:R} {s.StopAge:R} {s.Position.X:R} {s.Position.Y:R} {s.Velocity.X:R} {s.Velocity.Y:R}"));
                }
                continue;
            }
            writer.WriteLine(FormattableString.Invariant($"match {step} {match.Score(0)} {match.Score(1)} {match.Ball.Owner} {match.Ball.Position.X:R} {match.Ball.Position.Y:R} {match.Fleet.Units.Count} {match.Combat.Shots.Count}"));
            foreach (var p in match.Players)
                writer.WriteLine(FormattableString.Invariant($"player {step} {p.Id} {p.Health} {p.Position.X:R} {p.Position.Y:R} {p.Sight.X:R} {p.Sight.Y:R} {p.Last.Move.X:R} {p.Last.Move.Y:R}"));
            foreach (var u in match.Fleet.Units.OrderBy(unit=>unit.Id))
                writer.WriteLine(FormattableString.Invariant($"robot {step} {u.Id} {(int)u.Role} {u.Health} {u.Position.X:R} {u.Position.Y:R} {u.Heading.X:R} {u.Heading.Y:R} {u.Age:R}"));
        }
        if (firstShotStep >= 0) return;
        writer.WriteLine($"result {(match.Finished ? 1 : 0)} {match.Score(0)} {match.Score(1)}");
    }
}
