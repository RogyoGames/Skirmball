#include "RelayPractice.h"

#if !UE_BUILD_SHIPPING
#include "../Match/SportCourt.h"

namespace Skirmball
{
FSeatCommand FRelayPractice::Choose(const FPracticeCourtView& View, int Seat)
{
    if (View.GoalTick != LastGoal)
    {
        *this = {};
        LastGoal = View.GoalTick;
    }
    if (View.RestartTeam >= 0) { AttackingTeam = View.RestartTeam; }
    const int First = AttackingTeam * 4, Second = First + 1, Third = First + 2;
    const int Defender = (1 - AttackingTeam) * 4;
    const float Side = AttackingTeam == 0 ? 1.f : -1.f;
    const FPoint Start {5.f * Side, 0.f}, Relay {13.f * Side, 2.f}, Finish {21.f * Side, -1.5f};
    const FPoint Goal {FSportCourt::GoalLine() * Side, 0.f};
    const auto Position = View.Positions[Seat];
    const auto Near = [](FPoint A, FPoint B, float Range) { return (A - B).LengthSquared() <= Range * Range; };
    const bool InFormation = Near(View.Positions[Second], Relay, 2.f) && Near(View.Positions[Third], Finish, 2.f);
    if (View.Carrier >= 0) { LastCarrier = View.Carrier; }
    if (SelectorCooldown > 0) { --SelectorCooldown; }
    const bool Carrying = View.Carrier == Seat;
    bSawDefenderDown |= !View.Active[Defender];
    FSeatCommand Cmd;
    FPoint Destination = Position, ThrowTo {};
    uint8_t Requested = 0;
    int Duration = 0;
    if (Seat == First)
    {
        Destination = (View.Carrier < 0 && LastCarrier != First && LastCarrier != Second) ? View.Ball : Start;
        if (LastCarrier == Second || LastCarrier == Third) { Destination = {-2.f * Side, -4.f}; }
        if (Carrying && Near(Position, Start, 2.f) && InFormation)
        {
            if (View.Active[Defender] && Near(View.Positions[Defender], Position, 8.f))
            {
                Cmd.Aim = UnitDirection(View.Positions[Defender] - Position);
                Cmd.Focus = 153;
                Cmd.Held = Fire;
            }
            if (bSawDefenderDown)
            {
                Requested = Through;
                ThrowTo = View.Positions[Second] + View.Velocities[Second] * .18f;
                const float Range = std::sqrt((ThrowTo - View.Ball).LengthSquared());
                Duration = int(std::round(39.f * std::clamp((Range - 3.69f) / 10.98f, 0.f, 1.f)));
            }
        }
    }
    else if (Seat == Second || Seat == Third)
    {
        Destination = Seat == Second ? Relay : Finish;
        const int Passer = Seat == Second ? First : Second;
        if (View.Carrier < 0 && LastCarrier == Passer && Near(View.Ball, Position, 7.f))
        {
            // Aim for the approaching pass instead of chasing its last received position.
            const float SpeedSquared = View.BallVelocity.LengthSquared();
            const float Lead = SpeedSquared > 1.f
                ? std::clamp((Position - View.Ball).Dot(View.BallVelocity) / SpeedSquared, 0.f, .24f) : 0.f;
            Destination = View.Ball + View.BallVelocity * Lead;
        }
        if (Carrying && Seat == Second && Near(Position, View.Positions[Third], 11.4f))
        {
            if (View.Receiver == Third) { Requested = Pass; Duration = 12; ThrowTo = View.Positions[Third]; }
            else if (!SelectorCooldown) { Cmd.Receiver = 1; SelectorCooldown = 18; }
        }
        else if (Carrying && Seat == Third)
        {
            Destination = Finish;
            if (Near(Position, Goal, 22.f)) { Requested = Shot; Duration = 37; ThrowTo = Goal; }
        }
    }
    else if (Seat == Defender)
    {
        const bool Closing = View.Carrier == First && Near(View.Positions[First], Start, 2.f) && InFormation;
        Destination = Closing ? View.Positions[First] : FPoint{16.f * Side, -5.f};
    }
    else
    {
        Destination = {Seat / 4 == AttackingTeam ? -8.f * Side : (22.f + float(Seat % 4)) * Side,
            Seat % 2 == 0 ? 8.f : -8.f};
    }
    const auto Gap = Destination - Position;
    if (Gap.LengthSquared() < 9.f)
    {
        Cmd.Move = (Gap * .65f - View.Velocities[Seat] * .12f).Limited();
    }
    else { Cmd.Move = FSportCourt::SteerAroundCover(Position, Destination); }
    if (ReleaseCooldown > 0) { --ReleaseCooldown; }
    if (!Carrying) { Charge = 0; HoldTicks = 0; }
    if (Requested && !Charge && !ReleaseCooldown)
    {
        Charge = Requested;
        ThrowDirection = UnitDirection(ThrowTo - View.Ball);
        HoldTicks = std::max(Duration, 1);
    }
    if (Charge)
    {
        if (Requested == Charge) { ThrowDirection = UnitDirection(ThrowTo - View.Ball, ThrowDirection); }
        Cmd.Move = ThrowDirection * .22f;
        if (HoldTicks > 0) { Cmd.Held |= Charge; --HoldTicks; }
        else { Charge = 0; ReleaseCooldown = 45; }
    }
    Cmd.Pressed = Cmd.Held & ~PreviousButtons;
    Cmd.Released = PreviousButtons & ~Cmd.Held;
    PreviousButtons = Cmd.Held;
    return Cmd;
}
}
#endif
