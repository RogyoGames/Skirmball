using System.Globalization;
using System.Numerics;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;
if (args.Length == 2 && args[1] == "--capacities")
{
    using var source = File.OpenRead(args[0]);
    CapacityReference.Verify(new SportCourt(source));
    return;
}
if (args.Length == 2 && args[1] == "--preparation")
{
    using var source = File.OpenRead(args[0]);
    PreparationReference.Verify(new SportCourt(source));
    return;
}
if (args.Length != 3) throw new ArgumentException("Supply court, input script and trace output.");
using var courtStream = File.OpenRead(args[0]);
var court = new SportCourt(courtStream);
var match = new SportMatch(court, 2);
SportChallenger? player = null;
string last = "";
int tick = 0;
using var trace = new StreamWriter(args[2]);
foreach (string line in File.ReadLines(args[1]))
{
    if (line.Length == 0 || line.StartsWith('#')) continue;
    string[] fields = line.Split(' ', StringSplitOptions.RemoveEmptyEntries);
    string name = fields[0];
    if (name != last)
    {
        player = new SportChallenger(0, 0, 0, new Vector2(float.Parse(fields[1]), float.Parse(fields[2])));
        tick = 0;
        last = name;
    }
    var body = player ?? throw new InvalidOperationException();
    Vector2 Axis(int start) => new(float.Parse(fields[start]) / 127f, float.Parse(fields[start+1]) / 127f);
    var input = new SportInput(Axis(4), Axis(6), float.Parse(fields[8])/255f, fire:fields[11]=="1", dash:fields[9]=="1", square:fields[10]=="1");
    for (int i=0; i<int.Parse(fields[3]); ++i)
    {
        Vector2 middle = default;
        var channels = new List<float>();
        for (int half=0; half<2; ++half)
        {
            body.Drive(match, input, 1f/120);
            body.FinishInput(input);
            if (half==0) middle=body.Position;
            var motor=body.Motor;
            channels.AddRange([body.Position.X,body.Position.Y,body.Last.Move.X,body.Last.Move.Y,motor.Facing.X,motor.Facing.Y,body.Sight.X,body.Sight.Y,
                motor.Dashing?1:0,body.Last.Aim>.13f?1:0,body.Guard?1:0,motor.Covered&&!motor.Peeking?1:0,motor.DashTravel/19f]);
        }
        var m=body.Motor;
        float[] sample = [middle.X,middle.Y,m.Position.X,m.Position.Y,m.Velocity.X,m.Velocity.Y,m.Facing.X,m.Facing.Y,body.Sight.X,body.Sight.Y,m.DashTravel,m.Dashing?1:0,m.Covered?1:0,m.Peeking?1:0,input.Move.X,input.Move.Y];
        trace.WriteLine(name+" "+(++tick)+" "+string.Join(" ",sample.Concat(channels).Select(value=>value.ToString("R"))));
    }
}
