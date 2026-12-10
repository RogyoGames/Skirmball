using System.Numerics;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal static class CapacityReference
{
    internal static void Verify(Func<int, SportMatch> createMatch)
    {
        var match = createMatch(2);
        var body = match.Players[0];
        void Require(bool expected, string action)
        {
            if (!expected) throw new InvalidOperationException(action);
        }
        void Drive(byte focus, bool fire = false)
        {
            var input = new SportInput(Vector2.Zero, Vector2.Zero, focus / 255f, fire: fire);
            body.Drive(match, input, 1f/120);
            match.Combat.Use(match, body, input);
            body.FinishInput(input);
        }

        body.Kit.Cycle(-1);
#if SEEDED_SPORT_MATCH
        body.Damage(30);
        Drive(165, true);
        Require(body.Health == 120 && !body.Healing && match.Combat.Shots.Count == 0, "Fire or partial focus activated healing");
        Drive(166);
        for (int i = 0; i < 26; ++i) Drive(166);
        Require(body.Healing && body.Health == 120, "Heal before one point accrued");
        Drive(166);
        Require(body.Health == 121 && body.HealRemaining == 89, "Timed healing from personal reserve");
        Drive(0);
        Drive(255);
        Require(!body.Healing, "Healing off");
        foreach (var capacity in new[] { SportCapacity.Shield, SportCapacity.Reflector, SportCapacity.Boost })
        {
            Require(body.Kit.Equip(capacity, true), $"Equip {capacity}");
            Drive(0);
            Drive(255);
        }
        Require(body.Shield == 90 && body.Reflector == 60 && body.Boost == 5, "Protection and boost");
        body.Damage(61, facingReflector: true);
        Require(body.Reflector == 0 && body.Shield == 89 && body.Health == 121, "Reflector then shield absorption");
#else
        body.Damage(2);
        Drive(165, true);
        Require(body.Health == 4 && !body.Healing && match.Combat.Shots.Count == 0, "Fire or partial focus activated healing");
        Drive(166);
        for (int i = 0; i < 280; ++i) Drive(166);
        Require(body.Healing && body.Health == 4, "Early healing or repeated focus edge");
        for (int i = 0; i < 14; ++i) Drive(166);
        Require(body.Health == 5, "Timed healing");
        Drive(0);
        Drive(255);
        Require(!body.Healing, "Healing off");
        foreach (var capacity in new[] { SportCapacity.Shield, SportCapacity.Reflector, SportCapacity.Boost })
        {
            Require(body.Kit.Equip(capacity, true), $"Equip {capacity}");
            Drive(0);
            Drive(255);
        }
        Require(body.Shield == 8 && body.Reflector == 6 && body.Boost == 5, "Protection and boost");
        body.Damage(7);
        Require(body.Reflector == 0 && body.Shield == 8 && body.Deflection == 1, "Reflector priority");
        body.Damage(3);
        Require(body.Shield == 5 && body.Health == 5, "Shield absorption");
#endif
        Console.WriteLine("PASS reference: focus edge, timed heal, shield, reflector, boost and absorption");
    }
}
