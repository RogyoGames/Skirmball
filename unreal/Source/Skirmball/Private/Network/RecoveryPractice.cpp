#include "RecoveryPractice.h"

#if !UE_BUILD_SHIPPING
#include "../Match/SportCourt.h"

namespace Skirmball
{
FSeatCommand FRecoveryPractice::Choose(const FPracticeCourtView& View, int Seat)
{
    if (View.RestartTeam >= 0) { ServingSeat = 4 * View.RestartTeam; }
    const FPoint Position = View.Positions[Seat];
    FSeatCommand Command;
    if (Seat % 4 != 0)
    {
        const FPoint Lane {Seat < 4 ? -10.f : 10.f, Seat % 2 ? 8.f : -8.f};
        if ((Lane - Position).LengthSquared() > .36f) { Command.Move = FSportCourt::SteerAroundCover(Position, Lane); }
        return Command;
    }
    if (View.Carrier < 0)
    {
        const FPoint Spot = Seat == ServingSeat ? View.Ball : View.Ball + FPoint{Seat < 4 ? -4.1f : 4.1f, 0.f};
        if ((Spot - Position).LengthSquared() > .36f) { Command.Move = FSportCourt::SteerAroundCover(Position, Spot); }
        return Command;
    }
    // The carrier stops on receiving the ball, including after a successful tackle.
    if (Seat == View.Carrier || !View.Active[View.Carrier]) { return Command; }
    const FPoint Offset = View.Positions[View.Carrier] - Position;
    const float Distance = std::sqrt(Offset.LengthSquared());
    const FPoint Towards = UnitDirection(Offset, {Seat < 4 ? 1.f : -1.f, 0.f});
    if (Distance >= 3.65f && Distance <= 4.65f && View.Tick >= NextDashTick &&
        View.Velocities[View.Carrier].LengthSquared() < 3.f)
    {
        Command.Move = Towards;
        Command.Held = Command.Pressed = Dash;
        NextDashTick = View.Tick + 36;
    }
    else if (View.Tick >= NextDashTick)
    {
        const float Error = Distance - 4.1f;
        Command.Move = (Towards * (Error * .55f) - View.Velocities[Seat] * .10f).Limited(.85f);
    }
    return Command;
}
}
#endif
