using System.Globalization;
using System.Numerics;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class ActionReference
{
    internal static void Record(Func<int, SportMatch> createMatch, string scenarios, string output)
    {
        using var writer = new StreamWriter(output);
        foreach (var row in File.ReadLines(scenarios))
        {
            if (string.IsNullOrWhiteSpace(row) || row.StartsWith('#')) continue;
            var cells = row.Split(' ', StringSplitOptions.RemoveEmptyEntries);
            float N(int i) => float.Parse(cells[i], CultureInfo.InvariantCulture);
            Vector2 Point(int i) => new(N(i), N(i+1));
            var match = createMatch(2);
            var input = new SportInput[4];
            var human = new[] {true,true,true,true};
            match.Players[0].Kit.Equip((SportCapacity)(int)N(2), true);
            match.Players[2].Kit.Equip((SportCapacity)(int)N(3), true);
            for (int i=0; i<4; i++) match.Players[i].Motor.Place(Point(4+i*2));
            for (int step=0; step<N(1); step++)
            {
                for (int axis=0; axis<2; axis++)
                {
                    int i=16+axis*3;
                    bool on=step>=N(i+1) && step<N(i+2);
                    int action=on ? (int)N(i) : 0;
                    input[axis*2]=new SportInput(Point(12+axis*2), Vector2.Zero, on ? N(22+axis) : 0,
                        fire:(action&16)!=0, dash:(action&8)!=0, cross:(action&1)!=0,
                        square:(action&4)!=0, triangle:(action&2)!=0, clearance:(action&32)!=0);
                }
                match.Step(input, human, 1f/120);
                var values = new List<float> { match.Ball.Owner, match.Combat.Shots.Count, match.Combat.Emitters.Count };
                foreach (var player in match.Players)
                {
                    values.AddRange([player.Position.X, player.Position.Y, player.Health, player.Sight.X, player.Sight.Y,
                        player.Motor.DashTravel, player.Motor.Dashing?1:0, player.Guard?1:0, player.Shield, player.Reflector]);
                }
                foreach (var shot in match.Combat.Shots.OrderBy(s=>s.Position.X).ThenBy(s=>s.Position.Y))
                    values.AddRange([shot.Style, shot.Position.X, shot.Position.Y, shot.Velocity.X, shot.Velocity.Y]);
                foreach (var e in match.Combat.Emitters.OrderBy(e=>e.Owner).ThenBy(e=>e.Mobile))
                    values.AddRange([e.Owner,e.Mobile?1:0,e.Offensive?1:0,e.Position.X,e.Position.Y,e.Heading.X,e.Heading.Y]);
                writer.WriteLine(cells[0]+" "+step+" "+string.Join(" ",values.Select(v=>v.ToString("R"))));
            }
        }
    }
}
