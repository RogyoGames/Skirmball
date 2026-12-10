using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class PreparationReference
{
    internal static void Verify(Func<int, SportMatch> createMatch)
    {
        static void Require(bool value, string action)
        {
            if (!value) throw new InvalidOperationException(action);
        }
        foreach (int size in new[] {2,4})
        {
            var match = createMatch(size);
            var kit = match.Players[0].Kit;
            Require(match.Time == 0 && match.Score(0) == 0 && match.Score(1) == 0 && match.Ball.Owner == -1, "Fresh match");
#if SEEDED_SPORT_MATCH
            Require(kit.Credits == 0 && kit.Items.SequenceEqual(new[]{SportCapacity.Rifle,SportCapacity.Grenade,SportCapacity.Heal}), "Opening kit");
            Require(kit.Equip(SportCapacity.Sniper,true) && kit.Credits == 0, "Five-credit starting trade");
            Require(kit.Equip(SportCapacity.Heal,true) && kit.Items[2] == SportCapacity.Sniper && kit.Credits == 0, "Swap an owned item");
            Require(kit.RemoveStartingSlot() && kit.Credits == 5 && kit.AddStartingSlot() && kit.Active == SportCapacity.Rifle && kit.Credits == 0, "Remove and refill slot");
#else
            Require(kit.Credits == 12 && kit.Items.SequenceEqual(new[]{SportCapacity.Rifle,SportCapacity.Grenade,SportCapacity.Heal}), "Opening kit");
            Require(kit.Equip(SportCapacity.Sniper,true) && kit.Credits == 11, "Trade in rifle");
            Require(kit.Equip(SportCapacity.Heal,true) && kit.Items[2] == SportCapacity.Sniper && kit.Credits == 11, "Swap an owned item");
            Require(kit.RemoveStartingSlot() && kit.Credits == 14 && kit.AddStartingSlot() && kit.Active == SportCapacity.Pistol && kit.Credits == 12, "Remove and refill slot");
#endif
            var roster = new FleetComposition();
            for (int i=0; i<FleetComposition.RoleCount; ++i) roster.Set((FleetRole)i,0);
            roster.Set(FleetRole.Heavy,2);
            match.Fleet.Configure(roster);
            match.ConfigureAi(AiLevel.Inactive,AiLevel.Inactive,AiLevel.Inactive);
            var start = match.Players.Select(p=>p.Position).ToArray();
            var human = new bool[2*size];
            var controls = new SportInput[2*size];
            for (int i=0; i<800; ++i) match.Step(controls,human,1f/120);
            Require(match.Players.Select(p=>p.Position).SequenceEqual(start), "Inactive Challengers moved");
            Require(match.Fleet.Units.Count==2 && match.Fleet.Units.All(p=>p.Role==FleetRole.Heavy), "Fleet composition");
        }
        Console.WriteLine("PASS Unity preparation: 2v2, 4v4, opening kit, credits, slot trades, inactive AI and custom fleet");
    }
}
