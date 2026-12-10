#if SEEDED_SPORT_MATCH
using System.Numerics;
using System.Reflection;

internal static class PortalReference
{
    internal static void Record(string playerAssembly, string path)
    {
        var code = Assembly.LoadFrom(Path.GetFullPath(playerAssembly));
        var diagram = code.GetType("BigCrimeToon.Runtime.UnityIntegration.Presentation.Views.Geometry.PowerDiagram", true)!;
        var solve = diagram.GetMethod("Solve")!;
        var cell = diagram.GetMethod("Cell")!;
        using var output = new StreamWriter(path);
        foreach (float aspect in new[] {1.1f, 1280f / 765, 1920f / 918, 3440f / 1224})
        foreach (float sign in new[] {-1f, 1f})
        {
            var model = Activator.CreateInstance(diagram)!;
            var middle = new Vector2(aspect / 2, .5f);
            var towardHome = new Vector2(sign * .43f * aspect, sign * .28f);
            Vector2[] sites = [middle, middle + towardHome, middle - towardHome, default];
            float[] share = [1, 0, 0, 0], velocity = new float[2];
            int frame = 0;
            foreach (var (field, home, away, frames) in new[] {(true,false,false,1),(true,true,false,90),(true,true,true,90),
                         (false,true,true,75),(false,false,true,75),(true,false,true,30),(true,false,false,9),
                         (true,false,true,8),(true,true,true,5),(true,false,false,120)})
            {
                int rooms = (home ? 1 : 0) + (away ? 1 : 0);
                float wanted = field ? (rooms == 2 ? .18f : .27f) : 1f / Math.Max(1,rooms);
                for (int step = 0; step < frames; step++, frame++)
                {
                    float dt = frame % 17 == 0 ? 1f/55 : 1f/144;
                    float decay = MathF.Exp(-15 * dt);
                    for (int team = 0; team < 2; team++)
                    {
                        float target = (team == 0 ? home : away) ? wanted : 0;
                        float distance = share[1+team] - target;
                        float move = (velocity[team] + 15 * distance) * dt;
                        velocity[team] = (velocity[team] - 15 * move) * decay;
                        float residual = (distance + move) * decay;
                        share[1+team] = Math.Clamp(target + residual, 0, 1);
                        if (Math.Abs(residual) < .00004f && Math.Abs(velocity[team]) < .0005f)
                        { share[1+team] = target; velocity[team] = 0; }
                    }
                    share[0] = Math.Max(0, 1 - share[1] - share[2]);
                    int[] groups = [share[0] > .0001f ? 1 : 0, share[1] > .0001f ? 2 : 0, share[2] > .0001f ? 4 : 0, 0];
                    int members = groups[0] | groups[1] | groups[2];
                    solve.Invoke(model, [sites, members, groups, share, aspect, null, null]);
                    var values = new List<float> {frame, aspect, sign, dt, field ? 1 : 0, home ? 1 : 0, away ? 1 : 0};
                    for (int i = 0; i < 3; i++)
                    {
                        var polygon = cell.Invoke(model, [i])!;
                        var type = polygon.GetType();
                        var centroid = (Vector2)type.GetProperty("Centroid")!.GetValue(polygon)!;
                        var area = (float)type.GetProperty("Area")!.GetValue(polygon)!;
                        values.AddRange([area, centroid.X, centroid.Y]);
                    }
                    output.WriteLine(string.Join(" ", values.Select(v => v.ToString("R"))));
                }
            }
        }
    }
}
#endif
