#if SEEDED_SPORT_MATCH
using System.Numerics;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class LockerReference
{
    internal static void Record(Func<int, SportMatch> create, string output)
    {
        using var writer = new StreamWriter(output);
        using var commands = new StreamWriter(output + ".inputs");
        foreach (int size in new[] {2, 4})
        {
            var match = create(size);
            match.ConfigureAi(AiLevel.Inactive, AiLevel.Inactive, AiLevel.Inactive);
            var human = Enumerable.Repeat(true, size * 2).ToArray();
            var inputs = new SportInput[size * 2];
            bool[] entered = new bool[2], exited = new bool[2];
            for (int team = 0; team < 2; team++)
            {
                var player = match.Players[team * size];
                player.Kit.RemoveStartingSlot();
                player.Motor.Place(match.Room(team).ToWorld(new Vector2(0, -1)));
            }
            for (int step = 0; step < 3800; step++)
            {
                for (int team = 0; team < 2; team++)
                {
                    var room = match.Room(team);
                    var player = match.Players[team * size];
                    Vector2 move = Vector2.Zero;
                    if (step < 350)
                    {
                        Vector2 goal = step < 155 ? room.ToWorld(new Vector2(0, 4.65f)) : room.Station(0);
                        move = goal - player.Position;
                        if (move.LengthSquared() > 1f) move = Vector2.Normalize(move);
                    }
                    else if (player.InLocker) move = room.ExitDirection(player.Position);
                    commands.WriteLine(FormattableString.Invariant($"{size} {team} {step} {move.X:R} {move.Y:R}"));
                    inputs[team * size] = new SportInput(move, Vector2.Zero, square: step >= 290 && step < 320);
                }
                match.Step(inputs, human, 1f / 120);
                for (int team = 0; team < 2; team++)
                {
                    var room = match.Room(team);
                    var p = match.Players[team * size];
                    entered[team] |= p.InLocker;
                    exited[team] |= entered[team] && !p.InLocker;
                    int sold = 0;
                    for (int i = 0; i < size * 2; i++) if (room.Sold(i)) sold |= 1 << i;
                    writer.WriteLine(FormattableString.Invariant($"locker{size}{team} {step} {(p.InLocker ? 1 : 0)} {(match.DoorOpen(4 + team) ? 1 : 0)} {sold} {(int)room.Offer(0)} {p.Kit.Credits} {(int)p.Kit.Active} {p.Position.X:R} {p.Position.Y:R} {p.Motor.Facing.X:R} {p.Motor.Facing.Y:R}"));
                }
            }
            for (int team = 0; team < 2; team++)
            {
                if (!exited[team] || match.Players[team * size].Kit.Credits != 0 || match.Room(team).Sold(0) || (int)match.Room(team).Offer(0) != 4)
                    throw new InvalidOperationException("The scripted visit did not complete");
            }
        }
    }
}
#endif
