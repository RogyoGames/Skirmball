using System.Globalization;
using System.Numerics;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;
if (args.Length < 2) throw new ArgumentException("Supply the Unity Court.json and a verification mode.");
var courtPath = Path.GetFullPath(args[0]);
using var courtStream = File.OpenRead(courtPath);
var court = new SportCourt(courtStream);
#if LEGACY_SPORT_MATCH
SportMatch CreateMatch(int size) => new SportMatch(court, size);
#else
var assets = Directory.GetParent(courtPath)!.Parent!.Parent!;
using var designStream = File.OpenRead(Path.Combine(assets.FullName, "BigCrimeToon", "Resources", "Shutout", "Challenger.json"));
var design = BigCrimeToon.Runtime.Gameplay.Challenger.ChallengerDesign.Read(designStream);
#if SEEDED_SPORT_MATCH
SportMatch CreateMatch(int size) => new SportMatch(court, size, design, seed: 0);
#else
SportMatch CreateMatch(int size) => new SportMatch(court, size, design);
#endif
#endif
switch (args.Length, args[1])
{
    case (2, "--capacities"): CapacityReference.Verify(CreateMatch); return;
    case (2, "--preparation"): PreparationReference.Verify(CreateMatch); return;
#if SEEDED_SPORT_MATCH
    case (4, "--ball-drawn"): BallReference.Record(CreateMatch, args[2], args[3], Path.Combine(Path.GetDirectoryName(courtPath)!, "Challenger.txt")); return;
    case (4, "--exhibition-drawn"): ExhibitionReference.Record(CreateMatch, int.Parse(args[2]), args[3], drawingProgram: Path.Combine(Path.GetDirectoryName(courtPath)!, "Challenger.txt")); return;
    case (3, "--placement"): PlacementReference.Record(CreateMatch, args[2]); return;
    case (4, "--placement"): PlacementReference.Record(CreateMatch, args[2], args[3].Split(',').Select(int.Parse).ToArray()); return;
    case (3, "--rescue"): RescueReference.Record(CreateMatch, args[2]); return;
    case (3, "--rescue-optics"): RescueReference.Record(CreateMatch, args[2], optics: true); return;
    case (3, "--lockers"): LockerReference.Record(CreateMatch, args[2]); return;
    case (4, "--portal-views"): PortalReference.Record(args[2], args[3]); return;
    case (3, "--fleet-service"): FleetServiceReference.Record(CreateMatch, args[2]); return;
#endif
    case (5, "--exhibition-shots"): ExhibitionReference.Record(CreateMatch, int.Parse(args[3]), args[4], int.Parse(args[2])); return;
    case (4, "--exhibition"): ExhibitionReference.Record(CreateMatch, int.Parse(args[2]), args[3]); return;
    case (4, "--actions"): ActionReference.Record(CreateMatch, args[2], args[3]); return;
    case (4, "--ball"): BallReference.Record(CreateMatch, args[2], args[3]); return;
}
if (args.Length != 3) throw new ArgumentException("Supply court, input script and trace output.");
var match = CreateMatch(2);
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
